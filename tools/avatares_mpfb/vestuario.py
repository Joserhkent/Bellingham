"""Paso 4b — Adaptar la ropa de MPFB a lo que viste el integrante en sus fotos.

    blender -b data/avatares/joserh/joserh_03_textura.blend -P tools/avatares_mpfb/vestuario.py \
        -- data/avatares/joserh/perfil.json

perfil["vestuario"] admite:
  "polo": {"prenda": "casualsuit", "color": [r, g, b]}          recolorea la parte superior (0..1, sRGB)
  "pantalon": {"prenda": "casualsuit", "corte": "rodilla"|null,   corta el pantalón a short y desoculta
               "textura_foto": {"foto": "joserh_cuerpo.png",      la pierna; la tela sale de un recorte de
                                "recorte": [x0, y0, x1, y1]},     la foto de cuerpo entero (en espejo para
               "color": [r, g, b]}                                que el mosaico no tenga costuras)
  "cabello": {"color": [r, g, b]}                                 multiplica la textura del cabello
  "iris": {"color": [r, g, b]}                                    oscurece/tiñe solo el iris
Cada prenda queda con una imagen NUEVA (Principled + imagen) que el exportador glTF entiende.
Guarda <clave>_03b_vestuario.blend.
"""
import json
import os
import sys

import bmesh
import bpy
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import comun  # noqa: E402


def leer(img):
    w, h = img.size
    px = np.empty(w * h * 4, dtype=np.float32)
    img.pixels.foreach_get(px)
    return px.reshape(h, w, 4)


def nueva_imagen(nombre, px):
    h, w = px.shape[:2]
    img = bpy.data.images.new(nombre, w, h, alpha=True)
    img.pixels.foreach_set(px.astype(np.float32).ravel())
    img.pack()
    return img


def material_imagen(nombre, img, normal=None, rugosidad=0.8):
    m = bpy.data.materials.new(nombre)
    m.use_nodes = True
    nt = m.node_tree
    p = next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED")
    p.inputs["Roughness"].default_value = rugosidad
    t = nt.nodes.new("ShaderNodeTexImage")
    t.image = img
    nt.links.new(t.outputs["Color"], p.inputs["Base Color"])
    if normal is not None:
        tn = nt.nodes.new("ShaderNodeTexImage")
        tn.image = normal
        nm = nt.nodes.new("ShaderNodeNormalMap")
        nt.links.new(tn.outputs["Color"], nm.inputs["Color"])
        nt.links.new(nm.outputs["Normal"], p.inputs["Normal"])
    return m


def imagenes(mat):
    return [n.image for n in mat.node_tree.nodes if n.type == "TEX_IMAGE" and n.image] if mat and mat.use_nodes else []


def lum(px):
    return px[..., 0] * 0.2126 + px[..., 1] * 0.7152 + px[..., 2] * 0.0722


def recolorear(img, color, nombre):
    """Conserva el sombreado (luminancia relativa) y cambia el color; el blanco de la prenda -> color."""
    px = leer(img).copy()
    l = lum(px)
    ref = np.percentile(l[px[..., 3] > 0.5] if (px[..., 3] > 0.5).any() else l, 90)
    # sombreado suavizado: las arrugas de la textura original se atenúan para no ensuciar el color plano
    f = (0.72 + 0.28 * np.clip(l / max(ref, 1e-3), 0, 1.0))[..., None]
    px[..., :3] = np.clip(np.array(color)[None, None, :] * f, 0, 1)
    return nueva_imagen(nombre, px)


def tela_desde_foto(ruta, recorte, nombre, color=None):
    foto = bpy.data.images.load(ruta, check_existing=True)
    px = leer(foto)
    h = px.shape[0]
    x0, y0, x1, y1 = recorte
    parche = px[h - y1:h - y0, x0:x1]  # Blender guarda las filas de abajo hacia arriba
    if color is not None:  # igualar el tono medio al color pedido
        parche = parche.copy()
        parche[..., :3] *= np.array(color) / np.maximum(parche[..., :3].reshape(-1, 3).mean(0), 1e-3)
    fila = np.concatenate([parche, parche[:, ::-1]], axis=1)
    tile = np.concatenate([fila, fila[::-1]], axis=0)  # espejo 2×2: mosaico sin costuras
    tile = np.tile(tile, (4, 4, 1))
    tile[..., 3] = 1.0
    return nueva_imagen(nombre, np.clip(tile, 0, 1))


def cortar_pantalon(prenda, base, z_corte):
    """Borra la tela por debajo de z_corte y deja visible la pierna del cuerpo bajo el short."""
    mw = prenda.matrix_world
    bm = bmesh.new()
    bm.from_mesh(prenda.data)
    borrar = [v for v in bm.verts if (mw @ v.co).z < z_corte]
    bmesh.ops.delete(bm, geom=borrar, context="VERTS")
    bm.to_mesh(prenda.data)
    bm.free()
    for m in base.modifiers:  # el Mask "Delete.<prenda>" ocultaba toda la pierna bajo el pantalón
        if m.type == "MASK" and m.vertex_group.startswith("Delete.") and prenda.name.split(".")[-1] in m.vertex_group:
            g = base.vertex_groups[m.vertex_group]
            bw = base.matrix_world
            g.remove([v.index for v in base.data.vertices if (bw @ v.co).z < z_corte + 0.03])
    return len(borrar)


def main():
    perfil_path = os.path.abspath(comun.args_script()[0])
    perfil = json.load(open(perfil_path))
    carpeta = os.path.dirname(perfil_path)
    cfg = perfil.get("vestuario", {})
    base = comun.malla_base()
    arm = comun.armature_de(base)
    mallas = comun.mallas_del_personaje(base)

    def prenda(clave):
        return next((o for o in mallas if clave in o.name), None)

    if "pantalon" in cfg:
        c = cfg["pantalon"]
        ob = prenda(c["prenda"])
        z_cadera = (arm.matrix_world @ arm.data.bones["thigh_l"].head_local).z
        z_rodilla = (arm.matrix_world @ arm.data.bones["calf_l"].head_local).z
        if c.get("corte") == "rodilla":
            n = cortar_pantalon(ob, base, z_rodilla + 0.03)
            print(f"[pantalón] cortado a short en z={z_rodilla + 0.03:.2f} m ({n} vértices)")
        # Separar parte superior / inferior en dos materiales según la cadera
        orig = ob.material_slots[0].material
        normal = next((i for i in imagenes(orig) if "normal" in i.name.lower()), None)
        difusa = next(i for i in imagenes(orig) if "diffuse" in i.name.lower() or "normal" not in i.name.lower())
        tf = c.get("textura_foto")
        img_inf = tela_desde_foto(os.path.join(carpeta, tf["foto"]), tf["recorte"], f"{perfil['clave']}_short",
                                  c.get("color")) if tf else recolorear(difusa, c["color"], f"{perfil['clave']}_pantalon")
        mat_inf = material_imagen(f"{perfil['clave']}_pantalon", img_inf)
        sup = cfg.get("polo", {})
        img_sup = recolorear(difusa, sup["color"], f"{perfil['clave']}_polo") if sup.get("color") else difusa
        mat_sup = material_imagen(f"{perfil['clave']}_polo", img_sup, normal)
        ob.data.materials.clear()
        ob.data.materials.append(mat_sup)
        ob.data.materials.append(mat_inf)
        mw = ob.matrix_world
        for p in ob.data.polygons:
            p.material_index = 1 if (mw @ p.center).z < z_cadera + 0.06 else 0
        if tf:  # la tela de la foto se proyecta en caja (escala real ~ 25 cm por mosaico), no con las UV del jean
            uv = ob.data.uv_layers.active.data
            for p in ob.data.polygons:
                if p.material_index != 1:
                    continue
                n = p.normal
                for li in p.loop_indices:
                    v = mw @ ob.data.vertices[ob.data.loops[li].vertex_index].co
                    a, b = (v.y, v.z) if abs(n.x) > max(abs(n.y), abs(n.z)) else (v.x, v.z)
                    uv[li].uv = (a / 1.0, b / 1.0)

    if "cabello" in cfg:
        # cabello y cejas comparten el color del pelo del integrante
        for ob in [o for o in mallas if any(s in o.name for s in ("short0", "long0", "bob0", "afro", "pony", "braid", "eyebrow"))]:
            m = ob.material_slots[0].material
            img = next(iter(imagenes(m)), None)
            if img:
                px = leer(img).copy()
                l = lum(px)[..., None]
                px[..., :3] = np.clip(np.array(cfg["cabello"]["color"]) * (0.35 + 1.3 * l), 0, 1)
                nueva = nueva_imagen(f"{perfil['clave']}_{ob.name.split('.')[-1]}", px)
                for n in m.node_tree.nodes:
                    if n.type == "TEX_IMAGE" and n.image == img:
                        n.image = nueva
                print(f"[cabello] {ob.name} recoloreado")

    if "iris" in cfg:
        ob = next((o for o in mallas if "low-poly" in o.name or "high-poly" in o.name), None)
        if ob:
            m = ob.material_slots[0].material
            img = next(iter(imagenes(m)), None)
            px = leer(img).copy()
            sat = px[..., :3].max(-1) - px[..., :3].min(-1)
            iris = (sat > 0.12)[..., None]
            px[..., :3] = np.where(iris, np.array(cfg["iris"]["color"]) * (0.4 + lum(px)[..., None]), px[..., :3])
            nueva = nueva_imagen(f"{perfil['clave']}_ojos", np.clip(px, 0, 1))
            for n in m.node_tree.nodes:
                if n.type == "TEX_IMAGE" and n.image == img:
                    n.image = nueva
            print("[iris] recoloreado")

    salida = os.path.join(carpeta, f"{perfil['clave']}_03b_vestuario.blend")
    bpy.ops.wm.save_as_mainfile(filepath=salida)
    print(f"[OK] {salida}")


if __name__ == "__main__":
    main()
