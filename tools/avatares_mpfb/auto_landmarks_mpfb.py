"""Paso 2b (automático) — Generar tools/avatares_mpfb/landmarks_mpfb.json sin clicar vértices a mano.

  1) blender -b <clave>_01_base.blend -P auto_landmarks_mpfb.py -- render <dir>
       Render ortográfico frontal de la cabeza (sin cabello) + camara.json con la proyección.
  2) python landmarks_3ddfa.py --repo ~/refs/3DDFA_V2 --foto <dir>/mpfb_frente.png --vista frente \
         --salida <dir>/landmarks_mpfb_render.json
  3) blender -b <clave>_01_base.blend -P auto_landmarks_mpfb.py -- mapear <dir>
       Cada landmark 2D se convierte en un rayo ortográfico (+Y) que se lanza contra la malla base; el vértice
       más cercano al impacto es el landmark. Escribe landmarks_mpfb.json (válido para toda la topología MPFB).
Los puntos del contorno (0, 4, 12, 16) se proyectan sobre la silueta: si el rayo no impacta, se usa el vértice
de la malla más cercano a la línea del rayo.
"""
import json
import os
import sys

import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import comun  # noqa: E402

RES = 1024


def main():
    modo, carpeta = comun.args_script()[:2]
    carpeta = os.path.abspath(carpeta)
    os.makedirs(carpeta, exist_ok=True)
    base = comun.malla_base()
    co = comun.coords_mundo(base)
    cabeza = co[co[:, 2] > co[:, 2].max() - 0.26]
    cx = 0.0
    cz = cabeza[:, 2].max() - 0.12
    escala = 0.26  # ancho visible en metros
    cam_json = os.path.join(carpeta, "camara.json")

    if modo == "render":
        sc = bpy.context.scene
        for o in sc.objects:
            if o.type == "MESH" and o is not base and any(s in o.name.lower() for s in ("hair", "short", "long", "bob", "afro", "pony", "braid")):
                o.hide_render = True
        cam = bpy.data.objects.new("cam_lm", bpy.data.cameras.new("cam_lm"))
        cam.data.type = "ORTHO"
        cam.data.ortho_scale = escala
        cam.location = (cx, cabeza[:, 1].min() - 1.0, cz)
        cam.rotation_euler = (np.pi / 2, 0, 0)  # mira hacia +Y
        sc.collection.objects.link(cam)
        sc.camera = cam
        for nombre, rot, en in (("k", (60, 0, -25), 3.0), ("f", (60, 0, 25), 2.0)):
            l = bpy.data.objects.new(nombre, bpy.data.lights.new(nombre, "SUN"))
            l.data.energy = en
            l.rotation_euler = [np.radians(r) for r in rot]
            sc.collection.objects.link(l)
        try:
            sc.render.engine = "BLENDER_EEVEE_NEXT"
        except TypeError:
            sc.render.engine = "BLENDER_EEVEE"
        sc.render.resolution_x = sc.render.resolution_y = RES
        sc.render.filepath = os.path.join(carpeta, "mpfb_frente.png")
        bpy.ops.render.render(write_still=True)
        json.dump({"cx": cx, "cz": cz, "escala": escala, "res": RES}, open(cam_json, "w"))
        print("[OK] render", sc.render.filepath)
        return

    cam = json.load(open(cam_json))
    lm = json.load(open(os.path.join(carpeta, "landmarks_mpfb_render.json")))["landmarks"]
    dg = bpy.context.evaluated_depsgraph_get()
    # BVH sobre la malla ORIGINAL (índices de vértice estables; el Mask del evaluado los cambiaría)
    me = base.data
    verts = [base.matrix_world @ v.co for v in me.vertices]
    g = base.vertex_groups.get("HelperGeometry")
    auxiliar = {v.index for v in me.vertices if g and any(e.group == g.index and e.weight > 0.5 for e in v.groups)}
    caras = [p for p in me.polygons if not any(i in auxiliar for i in p.vertices)]
    bvh = BVHTree.FromPolygons(verts, [p.vertices[:] for p in caras])  # solo piel: sin cejas/pestañas auxiliares
    ymin = min(v.y for v in verts) - 1
    mapa = {}
    for k in comun.LANDMARKS_CLAVE:
        px, py = lm[k][:2]
        x = cam["cx"] + (px / cam["res"] - 0.5) * cam["escala"]
        z = cam["cz"] - (py / cam["res"] - 0.5) * cam["escala"]
        hit, normal, cara, dist = bvh.ray_cast(Vector((x, ymin, z)), Vector((0, 1, 0)))
        if hit is not None:
            vids = caras[cara].vertices
            vi = min(vids, key=lambda i: (verts[i] - hit).length)
        else:  # contorno fuera de la silueta: vértice más cercano a la recta del rayo
            vi = min(range(len(verts)), key=lambda i: (verts[i].x - x) ** 2 + (verts[i].z - z) ** 2 if verts[i].y < 0.1 and i not in auxiliar else 1e9)
        mapa[str(k)] = vi
        print(f"  landmark {k:2d} -> vértice {vi} {'(silueta)' if hit is None else ''}")
    json.dump({"malla": "MPFB2 basemesh (hm08)", "convencion": "ibug68", "metodo": "auto (render + 3DDFA_V2 + raycast)",
               "vertices": mapa}, open(comun.MAPA_LANDMARKS, "w"), indent=1)
    print("[OK]", comun.MAPA_LANDMARKS)


if __name__ == "__main__":
    main()
