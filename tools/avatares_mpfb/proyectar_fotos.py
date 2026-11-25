"""Paso 4 — Textura del rostro desde las fotos (frente, perfil izq., perfil der.) horneada en las UV de MPFB.

    blender -b data/avatares/joserh/joserh_02_rostro.blend -P tools/avatares_mpfb/proyectar_fotos.py \
        -- data/avatares/joserh/perfil.json

Para cada foto:
  1. Cámara afín (2×4, mínimos cuadrados) que lleva los landmarks 3D de la malla ya ajustada a los píxeles
     de la foto. Con ella cada vértice recibe una UV "foto_<vista>" (proyección de la foto sobre la cabeza).
  2. Peso por vértice = max(0, n·c)^4, con c la dirección hacia la cámara (producto vectorial de las filas
     de la cámara afín): cada zona toma la foto que la ve más de frente (frente / perfiles), como la mezcla
     por normal descrita en docs/avatares/GUIA_DIGITALIZACION_AVATARES.md §3.3.
  3. Fuera de la cabeza (debajo del mentón) se usa la piel base de MPFB teñida con el tono medio de las
     mejillas de la foto frontal, con una transición suave en el cuello.
Todo se hornea (Cycles, Emit) a una imagen 2048² en el UV original de MPFB y la piel queda como un
Principled BSDF simple con esa imagen, que el exportador glTF y nuestro Model.cpp entienden.
Salida: <clave>_piel.png y <clave>_03_textura.blend en data/avatares/<clave>/ (contienen datos biométricos:
no versionar sin el consentimiento del integrante).
"""
import json
import os
import sys

import bpy
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import comun  # noqa: E402

RES = 2048


def lin(c):
    return np.power(np.clip(c, 0, 1), 2.2)


def pixeles(img):
    w, h = img.size
    px = np.empty(w * h * 4, dtype=np.float32)
    img.pixels.foreach_get(px)
    return px.reshape(h, w, 4)  # fila 0 = parte INFERIOR de la imagen en Blender


def color_mejillas(img, lm):
    px = pixeles(img)
    h, w = px.shape[:2]
    muestras = []
    for a, b in ((2, 31), (14, 35), (3, 48), (13, 54)):  # entre contorno y nariz/boca: piel sin vello ni sombra
        x, y = (np.array(lm[a][:2]) + np.array(lm[b][:2])) / 2
        xi, yi = int(x), int(h - 1 - y)
        muestras.append(px[max(yi - 6, 0):yi + 7, max(xi - 6, 0):xi + 7, :3].reshape(-1, 3))
    return np.median(np.concatenate(muestras), axis=0)


def imagen_piel_base(mat):
    imgs = [n.image for n in mat.node_tree.nodes if n.type == "TEX_IMAGE" and n.image]
    if not imgs:
        return None
    dif = [i for i in imgs if any(s in i.name.lower() for s in ("diffuse", "albedo", "color", "skin"))
           and "normal" not in i.name.lower()]
    return (dif or imgs)[0]


def imagen_normal(mat):
    for n in mat.node_tree.nodes:
        if n.type == "TEX_IMAGE" and n.image and "normal" in n.image.name.lower():
            return n.image
    return None


def main():
    perfil_path = os.path.abspath(comun.args_script()[0])
    perfil = json.load(open(perfil_path))
    carpeta = os.path.dirname(perfil_path)
    clave = perfil["clave"]

    base = comun.malla_base()
    mapa = comun.cargar_mapa_landmarks()
    lm3d = comun.landmarks_mundo(base, mapa)
    me = base.data
    co = comun.coords_mundo(base)
    nrm = np.empty(len(me.vertices) * 3, dtype=np.float64)
    me.vertices.foreach_get("normal", nrm)
    nrm = nrm.reshape(-1, 3) @ np.array(base.matrix_world.to_3x3().inverted().transposed()).T
    nrm /= np.maximum(np.linalg.norm(nrm, axis=1, keepdims=True), 1e-9)

    # Región de cabeza: por encima del mentón, con transición de 4 cm en el cuello
    z_menton = lm3d[8].z
    cabeza = np.clip((co[:, 2] - (z_menton - 0.06)) / 0.04, 0, 1)
    cabeza = cabeza * cabeza * (3 - 2 * cabeza)
    # Por encima de las cejas la foto suele tener flequillo/sombra del cabello: se desvanece hacia la piel base
    z_cejas = max(lm3d[k].z for k in (17, 21, 22, 26) if k in lm3d)
    frente_ok = 1 - np.clip((co[:, 2] - (z_cejas + 0.008)) / 0.02, 0, 1)

    vistas, pesos, uvs = [], [], []
    frente_lm, frente_img = None, None
    for vista, rel in perfil.get("fotos", {}).items():
        ruta = os.path.join(carpeta, rel)
        if not os.path.exists(ruta):
            print(f"[aviso] falta {ruta}; se omite la vista {vista}")
            continue
        foto = json.load(open(ruta))
        img = bpy.data.images.load(os.path.join(os.path.dirname(ruta), foto["foto"]), check_existing=True)
        claves = [k for k in mapa if (vista == "frente" or (vista == "izq") == (lm3d[k].x >= -0.005)
                                      or abs(lm3d[k].x) < 0.005)]
        q = np.array([list(lm3d[k]) + [1.0] for k in claves])
        pix = np.array([foto["landmarks"][k][:2] for k in claves])
        a, res, *_ = np.linalg.lstsq(q, pix, rcond=None)  # (4, 2): pix = [x y z 1] · a
        err = np.sqrt(((q @ a - pix) ** 2).sum(1).mean())
        print(f"[{vista}] cámara afín con {len(claves)} landmarks, error medio {err:.1f} px")
        hacia_cam = -np.cross(a[:3, 0], a[:3, 1])
        hacia_cam /= np.linalg.norm(hacia_cam)
        p = np.c_[co, np.ones(len(co))] @ a
        uv = np.c_[p[:, 0] / foto["ancho"], 1.0 - p[:, 1] / foto["alto"]]
        dentro = (uv >= 0).all(1) & (uv <= 1).all(1)
        w = np.power(np.clip(nrm @ hacia_cam, 0, 1), 4) * dentro * cabeza * frente_ok
        vistas.append((vista, img))
        pesos.append(w)
        uvs.append(uv)
        if vista == "frente":
            frente_lm, frente_img = foto["landmarks"], img
    if not vistas and "piel_color" not in perfil:
        raise SystemExit("No hay ninguna foto con landmarks ni 'piel_color' en el perfil")

    pesos = np.array(pesos) if pesos else np.zeros((0, len(co)))
    cobertura = np.clip(pesos.sum(0) * 4, 0, 1) * cabeza * frente_ok
    # Mezcla secuencial: res = mix(res, foto_i, w_i / (w_1+...+w_i)) equivale al promedio ponderado
    acum = np.cumsum(pesos, axis=0)
    ratio = np.where(acum > 1e-6, pesos / np.maximum(acum, 1e-6), 0)

    loops_v = np.empty(len(me.loops), dtype=np.int64)
    me.loops.foreach_get("vertex_index", loops_v)
    uv_original = me.uv_layers.active.name
    for (vista, _), uv, r in zip(vistas, uvs, ratio):
        capa = me.uv_layers.new(name=f"foto_{vista}")
        capa.data.foreach_set("uv", uv[loops_v].astype(np.float32).ravel())
        attr = me.color_attributes.new(f"peso_{vista}", "FLOAT_COLOR", "POINT")
        attr.data.foreach_set("color", np.repeat(r[:, None], 4, 1).astype(np.float32).ravel())
    attr = me.color_attributes.new("cobertura_foto", "FLOAT_COLOR", "POINT")
    attr.data.foreach_set("color", np.repeat(cobertura[:, None], 4, 1).astype(np.float32).ravel())
    me.uv_layers[uv_original].active = True
    me.uv_layers[uv_original].active_render = True

    piel_mat = max((s.material for s in base.material_slots if s.material),
                   key=lambda m: sum(1 for p in me.polygons if base.material_slots[p.material_index].material == m))
    img_base = imagen_piel_base(piel_mat)
    img_norm = imagen_normal(piel_mat)
    tinte = np.ones(3)
    if img_base is not None and frente_img is None and "piel_color" in perfil:  # sin fotos: tono del perfil (sRGB)
        px = pixeles(img_base)[..., :3].reshape(-1, 3)
        px = px[px.mean(1) > 0.15]
        tinte = lin(np.array(perfil["piel_color"])) / np.maximum(lin(np.median(px, axis=0)), 1e-3)
        print(f"[tinte] sin fotos, piel base × {np.round(tinte, 3)}")
    if img_base is not None and frente_img is not None:
        px = pixeles(img_base)[..., :3].reshape(-1, 3)
        px = px[px.mean(1) > 0.15]  # fuera el fondo negro del atlas UV
        tinte = lin(color_mejillas(frente_img, frente_lm)) / np.maximum(lin(np.median(px, axis=0)), 1e-3)
        print(f"[tinte] piel base × {np.round(tinte, 3)}")

    # Material temporal de horneado
    bake = bpy.data.materials.new("tmp_bake_rostro")
    bake.use_nodes = True
    nt = bake.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    emis = nt.nodes.new("ShaderNodeEmission")
    nt.links.new(emis.outputs[0], out.inputs[0])

    def uvnode(nombre):
        n = nt.nodes.new("ShaderNodeUVMap")
        n.uv_map = nombre
        return n.outputs[0]

    def attrnode(nombre):
        n = nt.nodes.new("ShaderNodeAttribute")
        n.attribute_name = nombre
        return n.outputs["Fac"]

    def tex(img, uv, clip=False):
        n = nt.nodes.new("ShaderNodeTexImage")
        n.image = img
        n.extension = "CLIP" if clip else "REPEAT"
        nt.links.new(uv, n.inputs[0])
        return n.outputs[0]

    def mix(a, b, fac, modo="MIX"):
        n = nt.nodes.new("ShaderNodeMix")
        n.data_type = "RGBA"
        n.blend_type = modo
        if isinstance(fac, float):
            n.inputs["Factor"].default_value = fac
        else:
            nt.links.new(fac, n.inputs["Factor"])
        for i, s in ((6, a), (7, b)):
            if isinstance(s, tuple):
                n.inputs[i].default_value = s
            else:
                nt.links.new(s, n.inputs[i])
        return n.outputs[2]

    piel = (0.8, 0.6, 0.5, 1.0) if img_base is None else tex(img_base, uvnode(uv_original))
    piel = mix(piel, tuple(tinte) + (1.0,), 1.0, "MULTIPLY")
    foto_col = None
    for vista, img in vistas:
        c = tex(img, uvnode(f"foto_{vista}"), clip=True)
        foto_col = c if foto_col is None else mix(foto_col, c, attrnode(f"peso_{vista}"))
    nt.links.new(mix(piel, foto_col, attrnode("cobertura_foto")) if foto_col is not None else piel, emis.inputs[0])

    destino = bpy.data.images.new(f"{clave}_piel", RES, RES)
    nodo_dest = nt.nodes.new("ShaderNodeTexImage")
    nodo_dest.image = destino
    nt.nodes.active = nodo_dest

    originales = [s.material for s in base.material_slots]
    for s in base.material_slots:
        s.material = bake
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    sc.cycles.device = "CPU"
    sc.cycles.samples = 1
    for o in bpy.context.view_layer.objects:
        o.select_set(False)
    base.hide_set(False)
    base.select_set(True)
    bpy.context.view_layer.objects.active = base
    # Los Mask de MPFB ocultan la piel tapada por la ropa: sin desactivarlos esas zonas quedarían negras en la
    # textura (y se verían al cortar un pantalón o en el cuello del polo)
    mascaras = [m for m in base.modifiers if m.type == "MASK" and m.show_render]
    for m in mascaras:
        m.show_render = m.show_viewport = False
    bpy.ops.object.bake(type="EMIT", margin=16, use_clear=True)
    for m in mascaras:
        m.show_render = m.show_viewport = True
    for s, m in zip(base.material_slots, originales):
        s.material = m

    destino.filepath_raw = os.path.join(carpeta, f"{clave}_piel.png")
    destino.file_format = "PNG"
    destino.save()

    # Piel final: Principled simple (base color horneado + normal map de MPFB si existe)
    final = bpy.data.materials.new(f"{clave}_piel")
    final.use_nodes = True
    bsdf = next(n for n in final.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    t = final.node_tree.nodes.new("ShaderNodeTexImage")
    t.image = destino
    final.node_tree.links.new(t.outputs[0], bsdf.inputs["Base Color"])
    bsdf.inputs["Roughness"].default_value = 0.55
    if img_norm is not None:
        tn = final.node_tree.nodes.new("ShaderNodeTexImage")
        tn.image = img_norm
        tn.image.colorspace_settings.name = "Non-Color"
        nm = final.node_tree.nodes.new("ShaderNodeNormalMap")
        final.node_tree.links.new(tn.outputs[0], nm.inputs["Color"])
        final.node_tree.links.new(nm.outputs[0], bsdf.inputs["Normal"])
    for s in base.material_slots:  # MPFB separa labios, orejas, uñas... en instancias del mismo material
        s.material = final

    # Limpieza: capas auxiliares fuera (el exportador glTF exportaría cada UV como TEXCOORD_n)
    for vista, _ in vistas:
        me.uv_layers.remove(me.uv_layers[f"foto_{vista}"])
        me.color_attributes.remove(me.color_attributes[f"peso_{vista}"])
    me.color_attributes.remove(me.color_attributes["cobertura_foto"])
    bpy.data.materials.remove(bake)

    salida = os.path.join(carpeta, f"{clave}_03_textura.blend")
    bpy.ops.wm.save_as_mainfile(filepath=salida)
    print(f"[OK] {destino.filepath_raw} y {salida}")


if __name__ == "__main__":
    main()
