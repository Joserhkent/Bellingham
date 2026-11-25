#!/usr/bin/env python3
"""Paso 8 — Validar un avatar .glb contra la rúbrica y los límites del motor (sin dependencias).

    python3 tools/avatares_mpfb/validar_glb.py assets/avatars/joserh_mpfb.glb [...]

Comprueba: >= 20 huesos en el skin y <= 100 (MAX_BONES de shaders/model.vert), clips idle/walk/turn/react,
>= 6 visemas con los nombres del motor, a lo sumo 4 influencias por vértice (JOINTS_0 sin JOINTS_1),
UV presentes y modos de alfa. Devuelve código 1 si algo obligatorio falla.
"""
import json
import struct
import sys

VISEMAS = ["viseme_A", "viseme_E", "viseme_I", "viseme_O", "viseme_U", "viseme_MBP", "viseme_FV"]
CLIPS = ["idle", "walk", "turn", "react"]
MAX_BONES = 100


def leer_json(ruta):
    with open(ruta, "rb") as f:
        magic, version, _ = struct.unpack("<4sII", f.read(12))
        if magic != b"glTF" or version != 2:
            raise SystemExit(f"{ruta}: no es glTF 2.0 binario")
        largo, tipo = struct.unpack("<I4s", f.read(8))
        return json.loads(f.read(largo))


def validar(ruta):
    g = leer_json(ruta)
    errores = []
    huesos = max((len(s["joints"]) for s in g.get("skins", [])), default=0)
    if huesos < 20:
        errores.append(f"{huesos} huesos (< 20)")
    if huesos > MAX_BONES:
        errores.append(f"{huesos} huesos (> MAX_BONES={MAX_BONES} del shader)")
    clips = [a.get("name", "") for a in g.get("animations", [])]
    faltan_clips = [c for c in CLIPS if not any(c in n.lower() for n in clips)]
    if faltan_clips:
        errores.append(f"faltan clips {faltan_clips}")
    visemas = set()
    multi_influencia = False
    sin_uv = 0
    for m in g.get("meshes", []):
        visemas.update(m.get("extras", {}).get("targetNames", []))
        for p in m["primitives"]:
            multi_influencia |= "JOINTS_1" in p["attributes"]
            sin_uv += "TEXCOORD_0" not in p["attributes"]
    presentes = [v for v in VISEMAS if v in visemas]
    if len(presentes) < 6:
        errores.append(f"solo {len(presentes)} visemas con nombre del motor: {presentes}")
    if multi_influencia:
        errores.append("hay vértices con más de 4 influencias (JOINTS_1): exportar con export_influence_nb=4")
    alfa = {}
    for mat in g.get("materials", []):
        alfa[mat.get("alphaMode", "OPAQUE")] = alfa.get(mat.get("alphaMode", "OPAQUE"), 0) + 1
    print(f"{ruta}\n  huesos {huesos} | clips {clips} | visemas {sorted(visemas)}\n"
          f"  mallas {len(g.get('meshes', []))} | materiales {alfa} | primitivas sin UV {sin_uv}")
    for e in errores:
        print(f"  [FALLA] {e}")
    if not errores:
        print("  [OK] cumple rúbrica (>=20 huesos, 4 clips, >=6 visemas) y límites del motor")
    return not errores


if __name__ == "__main__":
    ok = all([validar(r) for r in sys.argv[1:]])
    sys.exit(0 if ok else 1)
