"""Paso 3 — Ajustar la forma del rostro MPFB a los landmarks 3D de la foto frontal (3DDFA_V2).

    blender -b data/avatares/joserh/joserh_01_base.blend -P tools/avatares_mpfb/ajustar_rostro.py \
        -- data/avatares/joserh/perfil.json

Método:
  1. Alineación de similitud (Umeyama) de los landmarks de la foto sobre los de la malla: quita escala,
     rotación y traslación de la foto; lo que queda es la diferencia de FORMA del rostro.
  2. Esa diferencia (atenuada por 'fuerza', con la profundidad ponderada por 'peso_profundidad' porque la z
     de una sola foto es la estimación menos fiable, y recortada a 'max_desplazamiento_m') se interpola a
     toda la cara con RBF Wendland C2 de soporte compacto ('radio_m'): fuera de ese radio nada se mueve.
  3. El mismo campo se aplica a TODAS las mallas del personaje (cuerpo, cejas, pestañas, dientes, cabello),
     así los proxies siguen pegados a la piel. Los ojos se desplazan rígidamente (no se deforman).
La topología, las UV, los grupos de vértices y los pesos de MPFB no cambian. Guarda <clave>_02_rostro.blend.
"""
import json
import os
import sys

import bpy
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import comun  # noqa: E402


def campo(x, centros, pesos, radio):
    out = np.zeros_like(x)
    for c, w in zip(centros, pesos):
        out += comun.wendland(np.linalg.norm(x - c, axis=1) / radio)[:, None] * w
    return out


def aplicar(obj, centros, pesos, radio):
    es_ojo = "eye" in obj.name.lower() and not any(s in obj.name.lower() for s in ("brow", "lash"))
    keys = obj.data.shape_keys.key_blocks if obj.data.shape_keys else None
    base = comun.coords_mundo(obj, keys[0] if keys else None)
    d = campo(base, centros, pesos, radio)
    if es_ojo:  # desplazamiento rígido por globo ocular (lado izquierdo / derecho)
        for lado in (base[:, 0] < 0, base[:, 0] >= 0):
            if lado.any():
                d[lado] = d[lado].mean(0)
    if not np.abs(d).max() > 1e-6:
        return 0.0
    bloques = list(keys) if keys else [None]
    for kb in bloques:  # el mismo campo en todos los shape keys conserva sus deltas relativos
        co = comun.coords_mundo(obj, kb) + d
        loc = comun.mundo_a_local(obj, co).astype(np.float32).ravel()
        (kb.data if kb else obj.data.vertices).foreach_set("co", loc)
    obj.data.update()
    return float(np.linalg.norm(d, axis=1).max())


def main():
    perfil_path = os.path.abspath(comun.args_script()[0])
    perfil = json.load(open(perfil_path))
    carpeta = os.path.dirname(perfil_path)
    cfg = {"fuerza": 0.8, "peso_profundidad": 0.5, "max_desplazamiento_m": 0.025, "radio_m": 0.09}
    cfg.update(perfil.get("ajuste_rostro", {}))

    ruta_foto = os.path.join(carpeta, perfil.get("fotos", {}).get("frente", "landmarks_frente.json"))
    if not os.path.exists(ruta_foto):  # integrante sin foto frontal todavía: rostro base de MPFB
        print(f"[ajuste] sin {os.path.basename(ruta_foto)}: se conserva el rostro de MPFB")
        bpy.ops.wm.save_as_mainfile(filepath=os.path.join(carpeta, f"{perfil['clave']}_02_rostro.blend"))
        return
    foto = json.load(open(ruta_foto))
    base = comun.malla_base()
    mapa = comun.cargar_mapa_landmarks()
    claves = [k for k in comun.LANDMARKS_CLAVE if k in mapa]

    q = np.array([list(v) for v in (comun.landmarks_mundo(base, mapa)[k] for k in claves)])
    p = comun.foto_a_blender([foto["landmarks"][k] for k in claves])
    s, r, t = comun.umeyama(p, q)
    p_al = (s * (r @ p.T)).T + t
    rms = float(np.sqrt(((p_al - q) ** 2).sum(1).mean()))
    print(f"[ajuste] residuo RMS tras alinear: {rms * 1000:.1f} mm (escala foto→m: {s:.5f})")
    if rms > 0.015:
        print("[AVISO] residuo > 15 mm: revisar landmarks_mpfb.json (¿pares izq./der. cruzados?) o la foto")

    d = (p_al - q) * cfg["fuerza"]
    d[:, 1] *= cfg["peso_profundidad"]  # Y = profundidad en Blender
    norma = np.linalg.norm(d, axis=1, keepdims=True)
    d *= np.minimum(1.0, cfg["max_desplazamiento_m"] / np.maximum(norma, 1e-9))

    phi = comun.wendland(np.linalg.norm(q[:, None] - q[None], axis=2) / cfg["radio_m"])
    pesos = np.linalg.solve(phi + 1e-6 * np.eye(len(q)), d)

    for obj in comun.mallas_del_personaje(base):
        mx = aplicar(obj, q, pesos, cfg["radio_m"])
        if mx > 0:
            print(f"  {obj.name}: desplazamiento máximo {mx * 1000:.1f} mm")

    salida = os.path.join(carpeta, f"{perfil['clave']}_02_rostro.blend")
    bpy.ops.wm.save_as_mainfile(filepath=salida)
    print(f"[OK] {salida}")


if __name__ == "__main__":
    main()
