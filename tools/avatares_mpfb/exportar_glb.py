"""Paso 7 — Limpiar y exportar el avatar a .glb (glTF 2.0) para Model.cpp (Assimp).

    blender -b data/avatares/joserh/joserh_05_clips.blend -P tools/avatares_mpfb/exportar_glb.py \
        -- data/avatares/joserh/perfil.json [assets/avatars/joserh_mpfb.glb]

Limpieza (sin aplicar modificadores, porque Blender no puede aplicarlos en mallas con shape keys):
  - Los Mask de MPFB (geometría auxiliar y piel tapada por la ropa) se convierten en borrado real de vértices.
  - Se quitan Subdivision y cualquier modificador que no sea Armature.
  - Materiales MakeSkin -> Principled BSDF simple (color base, normal map y alfa) que el exportador entiende;
    cejas, pestañas y cabello quedan con alphaMode MASK (alpha clip) para el discard del shader.
  - Texturas reducidas a 2048 px (piel) / 1024 px (resto).
Exporta: malla + skin (4 influencias, solo huesos deformantes) + morph targets con normales + acciones.
Escribe también <salida>_manifest.json con el mismo formato que los avatares actuales.
"""
import json
import math
import os
import sys

import bmesh
import bpy

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import comun  # noqa: E402

ALFA = ("eyebrow", "eyelash", "hair", "ceja", "pestana", "cabello")


def borrar_enmascarados(obj):
    """Convierte cada modificador Mask (grupo de vértices) en borrado real, conservando los shape keys."""
    mascaras = [m for m in obj.modifiers if m.type == "MASK" and m.mode == "VERTEX_GROUP" and m.vertex_group]
    if not mascaras:
        return 0
    ocultos = set()
    for m in mascaras:
        g = obj.vertex_groups.get(m.vertex_group)
        if g is None:
            continue
        for v in obj.data.vertices:
            dentro = any(e.group == g.index and e.weight > m.threshold for e in v.groups)
            if dentro == m.invert_vertex_group:  # Mask muestra el grupo (o lo oculta si está invertido)
                ocultos.add(v.index)
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bm.verts.ensure_lookup_table()
    bmesh.ops.delete(bm, geom=[bm.verts[i] for i in ocultos], context="VERTS")
    bm.to_mesh(obj.data)  # bmesh conserva las capas de shape keys
    bm.free()
    for m in mascaras:
        obj.modifiers.remove(m)
    return len(ocultos)


def material_simple(mat, alfa):
    if mat is None or not mat.use_nodes:
        return mat
    nodos = mat.node_tree.nodes
    bsdf = next((n for n in nodos if n.type == "BSDF_PRINCIPLED"), None)
    imgs = [n.image for n in nodos if n.type == "TEX_IMAGE" and n.image]
    simple = bsdf is not None and all(n.type in {"BSDF_PRINCIPLED", "OUTPUT_MATERIAL", "TEX_IMAGE", "NORMAL_MAP",
                                                 "UVMAP", "MATH"} for n in nodos)
    if simple and not alfa:
        return mat
    color = next((i for i in imgs if "normal" not in i.name.lower() and "rough" not in i.name.lower()), None)
    normal = next((i for i in imgs if "normal" in i.name.lower()), None)
    nuevo = bpy.data.materials.new(mat.name + "_gltf")
    nuevo.use_nodes = True
    nt = nuevo.node_tree
    p = next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED")
    p.inputs["Roughness"].default_value = 0.6
    if color is not None:
        t = nt.nodes.new("ShaderNodeTexImage")
        t.image = color
        nt.links.new(t.outputs["Color"], p.inputs["Base Color"])
        if alfa:
            # Patrón que el exportador glTF reconoce como alphaMode MASK: alfa -> Math(ROUND) -> Alpha
            r = nt.nodes.new("ShaderNodeMath")
            r.operation = "ROUND"
            nt.links.new(t.outputs["Alpha"], r.inputs[0])
            nt.links.new(r.outputs[0], p.inputs["Alpha"])
    elif bsdf is not None:
        p.inputs["Base Color"].default_value = bsdf.inputs["Base Color"].default_value
    else:
        p.inputs["Base Color"].default_value = tuple(mat.diffuse_color)
    if normal is not None:
        tn = nt.nodes.new("ShaderNodeTexImage")
        tn.image = normal
        tn.image.colorspace_settings.name = "Non-Color"
        nm = nt.nodes.new("ShaderNodeNormalMap")
        nt.links.new(tn.outputs["Color"], nm.inputs["Color"])
        nt.links.new(nm.outputs["Normal"], p.inputs["Normal"])
    return nuevo


def exportar(ruta, **opciones):
    """Llama al exportador glTF ignorando opciones que no existan en esta versión de Blender."""
    props = bpy.ops.export_scene.gltf.get_rna_type().properties.keys()
    ignoradas = [k for k in opciones if k not in props]
    if ignoradas:
        print(f"[aviso] opciones glTF no disponibles en esta versión: {ignoradas}")
    bpy.ops.export_scene.gltf(filepath=ruta, **{k: v for k, v in opciones.items() if k in props})


def main():
    args = comun.args_script()
    perfil = json.load(open(os.path.abspath(args[0])))
    clave = perfil["clave"]
    salida = os.path.abspath(args[1]) if len(args) > 1 else os.path.join(comun.RAIZ, "assets", "avatars", f"{clave}_mpfb.glb")

    base = comun.malla_base()
    arm = comun.armature_de(base)
    mallas = comun.mallas_del_personaje(base)
    for obj in mallas:
        n = borrar_enmascarados(obj)
        for m in list(obj.modifiers):
            if m.type != "ARMATURE":
                obj.modifiers.remove(m)
        alfa = any(s in obj.name.lower() for s in ALFA)
        for slot in obj.material_slots:
            slot.material = material_simple(slot.material, alfa)
        print(f"  {obj.name}: {len(obj.data.polygons)} caras" + (f", {n} vértices ocultos borrados" if n else ""))

    for img in bpy.data.images:
        if img.size[0] == 0:
            continue
        limite = 2048 if "piel" in img.name.lower() or "skin" in img.name.lower() else 1024
        if max(img.size) > limite:
            f = limite / max(img.size)
            img.scale(int(img.size[0] * f), int(img.size[1] * f))

    # El motor orienta a los avatares con yaw = atan2(-x, -z): el frente del modelo debe ser -Z en glTF, que es
    # +Y en Blender. MPFB mira a -Y, así que se gira el armature 180° (como estaban los <clave>_real.glb).
    arm.rotation_mode = "XYZ"
    arm.rotation_euler.z += math.pi

    for o in bpy.context.view_layer.objects:
        o.select_set(o in mallas or o is arm)
    os.makedirs(os.path.dirname(salida), exist_ok=True)
    exportar(salida, export_format="GLB", use_selection=True, export_yup=True,
             export_texcoords=True, export_normals=True, export_tangents=False,
             export_materials="EXPORT", export_image_format="AUTO",
             export_skins=True, export_influence_nb=4, export_all_influences=False, export_def_bones=True,
             export_morph=True, export_morph_normal=True, export_morph_tangent=False,
             export_animations=True, export_animation_mode="ACTIONS", export_force_sampling=True,
             export_frame_range=False, export_anim_single_armature=True, export_reset_pose_bones=True,
             export_optimize_animation_size=True, export_apply=False)

    claves_forma = sorted({kb.name for o in mallas if o.data.shape_keys for kb in o.data.shape_keys.key_blocks[1:]})
    manifiesto = {
        "avatar_name": perfil.get("nombre", clave), "key": clave, "origen": "MPFB2 + fotos (pipeline tools/avatares_mpfb)",
        "bones_count": sum(1 for b in arm.data.bones if b.use_deform),
        "has_jaw_bone": any("jaw" in b.name.lower() for b in arm.data.bones),
        "clips": sorted(a.name for a in bpy.data.actions if a.name in ("idle", "walk", "turn", "react", "sit")),
        "shape_keys": claves_forma,
        "geometry": {"triangles": sum(sum(len(p.vertices) - 2 for p in o.data.polygons) for o in mallas),
                     "height_m": round(max(v.co.z for v in base.data.vertices) * base.matrix_world.to_scale().z, 3)},
    }
    manifiesto["clips_count"] = len(manifiesto["clips"])
    manifiesto["shape_keys_count"] = len(claves_forma)
    with open(salida.replace(".glb", "_manifest.json"), "w") as f:
        json.dump(manifiesto, f, indent=2, ensure_ascii=False)
    print(f"[OK] {salida} ({os.path.getsize(salida) / 1e6:.1f} MB) {json.dumps(manifiesto, ensure_ascii=False)}")


if __name__ == "__main__":
    main()
