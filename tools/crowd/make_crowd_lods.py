# Genera los cuerpos de la multitud a partir de los GLB del equipo (solo LECTURA de assets/avatars/*_real.glb):
#   blender -b --factory-startup --python tools/crowd/make_crowd_lods.py -- assets/avatars assets/avatars/crowd
# Por cada integrante: quita shape keys (la multitud no habla), simplifica a ~4500 triángulos conservando los
# grupos de vértices (skinning) y el esqueleto, y exporta 2 variantes con ropa y cabello de otro color, para que
# la multitud no sean copias del equipo. Los clips idle/walk/sit/turn/react se exportan tal cual.
import bpy, sys, os, random

args = sys.argv[sys.argv.index("--") + 1:]
src_dir, out_dir = args[0], args[1]
os.makedirs(out_dir, exist_ok=True)
MEMBERS = ["joserh", "jean", "joaquin", "alex", "arnold"]
TARGET_TRIS = 4500
CLOTH = ("POLO", "JEANS", "JEAN_", "PANTALON", "SHORT", "Polo", "Shorts", "COSTURA", "ESTAMPA", "LOGO")
HAIR = ("CABELLO",)
SHIRTS = [(0.55, 0.06, 0.05), (0.04, 0.16, 0.45), (0.62, 0.55, 0.40), (0.08, 0.30, 0.12), (0.45, 0.45, 0.47),
          (0.70, 0.36, 0.05), (0.30, 0.08, 0.32), (0.80, 0.78, 0.72), (0.02, 0.02, 0.02), (0.20, 0.42, 0.55)]
PANTS = [(0.03, 0.05, 0.12), (0.20, 0.17, 0.12), (0.06, 0.06, 0.07), (0.30, 0.28, 0.22), (0.08, 0.14, 0.26)]
HAIRS = [(0.01, 0.005, 0.0), (0.06, 0.03, 0.01), (0.015, 0.01, 0.008)]


def tri_count(objs):
    n = 0
    for o in objs:
        for p in o.data.polygons:
            n += len(p.vertices) - 2
    return n


def flat_color(mat, rgb):
    mat.use_nodes = True
    nt = mat.node_tree
    bsdf = next((n for n in nt.nodes if n.type == "BSDF_PRINCIPLED"), None)
    if not bsdf:
        return
    inp = bsdf.inputs["Base Color"]
    for l in list(inp.links):
        nt.links.remove(l)
    inp.default_value = (*rgb, 1.0)


rng = random.Random(7)
made = []
for mi, member in enumerate(MEMBERS):
    src = os.path.join(src_dir, member + "_real.glb")
    if not os.path.exists(src):
        continue
    for variant in range(2):
        bpy.ops.wm.read_factory_settings(use_empty=True)
        bpy.ops.import_scene.gltf(filepath=src)
        meshes = [o for o in bpy.data.objects if o.type == "MESH"]
        for o in meshes:
            if o.data.shape_keys:
                bpy.context.view_layer.objects.active = o
                o.shape_key_clear()
        total = tri_count(meshes)
        ratio = min(1.0, TARGET_TRIS / max(total, 1))
        for o in meshes:
            if ratio >= 1.0 or len(o.data.polygons) < 60:
                continue
            bpy.context.view_layer.objects.active = o
            m = o.modifiers.new("lod", "DECIMATE")
            m.ratio = ratio
            m.use_collapse_triangulate = True
            # el decimado debe aplicarse antes del modificador Armature
            while o.modifiers[0].name != "lod":
                bpy.ops.object.modifier_move_up(modifier="lod")
            bpy.ops.object.modifier_apply(modifier="lod")
        shirt = SHIRTS[(mi * 2 + variant) % len(SHIRTS)]
        pants = PANTS[(mi + variant * 3) % len(PANTS)]
        hair = HAIRS[(mi + variant) % len(HAIRS)]
        for mat in bpy.data.materials:
            n = mat.name
            if any(k in n for k in HAIR):
                flat_color(mat, hair)
            elif any(k in n.upper() for k in ("PANTALON", "JEANS", "JEAN_", "SHORT")):
                flat_color(mat, pants)
            elif any(k in n for k in CLOTH):
                flat_color(mat, shirt)
        out = os.path.join(out_dir, f"crowd_{member}_{variant}.glb")
        bpy.ops.export_scene.gltf(filepath=out, export_format="GLB", export_animations=True, export_skins=True,
                                  export_morph=False, export_yup=True, export_apply=False)
        made.append((out, total, tri_count([o for o in bpy.data.objects if o.type == "MESH"])))
for out, a, b in made:
    print("CROWD_LOD", os.path.basename(out), a, "->", b)
