"""Paso 5 — Shape keys de visemas (viseme_rest, A, E, I, O, U, MBP, FV) con los nombres que usa el motor.

    blender -b data/avatares/joserh/joserh_03_textura.blend -P tools/avatares_mpfb/visemas.py \
        -- data/avatares/joserh/perfil.json [--posiciones landmarks_xyz.json]

No depende de un face rig: cada visema es la composición de 5 campos de deformación definidos a partir de
los landmarks de la boca (comisuras 48/54, labios 51/57/62/66, mentón 8, contorno 0/4/12/16):
  - mandibula(θ): rotación alrededor del eje X por la articulación temporomandibular (estimada bajo las
    sienes); peso 1 bajo la línea de los labios y 0 encima; la frontera sube hacia la articulación en las
    mejillas y se desvanece en el cuello y detrás de la oreja.
  - estirar(s) / redondear(s): escala horizontal de la región de los labios respecto al centro de la boca
    (con avance o retroceso en profundidad).
  - presionar(s): labios juntos y comprimidos (M, B, P).
  - fv(s): labio inferior arriba y atrás, bajo los incisivos superiores (F, V).
Como son campos en el espacio, se aplican igual a la piel, los dientes inferiores, la lengua y la barba:
todas las mallas reciben shape keys con el mismo nombre y Model::setViseme() las mueve a la vez.

--posiciones permite pasar coordenadas {landmark: [x, y, z]} en lugar de landmarks_mpfb.json (pruebas).
"""
import json
import math
import os
import sys

import bpy
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import comun  # noqa: E402

# θ en grados; el resto son intensidades 0..1
RECETAS = {
    "viseme_rest": {},
    "viseme_A": {"theta": 13, "estirar": 0.25, "abrir_sup": 0.6},
    "viseme_E": {"theta": 7, "estirar": 0.7, "abrir_sup": 0.3},
    "viseme_I": {"theta": 4, "estirar": 1.0},
    "viseme_O": {"theta": 10, "redondear": 0.75, "abrir_sup": 0.3},
    "viseme_U": {"theta": 4, "redondear": 1.0},
    "viseme_MBP": {"presionar": 1.0},
    "viseme_FV": {"theta": 2, "fv": 1.0},
}


def smooth(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0, 1)
    return t * t * (3 - 2 * t)


class Boca:
    def __init__(self, lm):
        g = {k: np.array(v, dtype=np.float64) for k, v in lm.items()}
        self.c_der, self.c_izq = g[48], g[54]
        self.centro = (g[62] + g[66]) / 2
        self.z_labios = self.centro[2]
        self.semiancho = np.linalg.norm(self.c_izq - self.c_der) / 2
        self.alto_labios = max(g[51][2] - g[57][2], 0.01)
        self.menton = g[8]
        sien = (g[0] + g[16]) / 2
        self.ancho_cara = abs(g[16][0] - g[0][0]) / 2
        mand = (g[4] + g[12]) / 2
        self.pivote = np.array([self.centro[0], sien[1] + 0.01, sien[2] - 0.25 * (sien[2] - mand[2])])

    def peso_boca(self, p):
        d = p - self.centro
        w = np.exp(-(d[:, 0] / (1.4 * self.semiancho)) ** 2 - (d[:, 2] / (0.9 * self.alto_labios)) ** 2)
        return w * smooth(self.centro[1] + 0.03, self.centro[1] + 0.01, p[:, 1])  # solo la parte delantera

    def peso_mandibula(self, p):
        lat = np.clip((np.abs(p[:, 0] - self.centro[0]) - self.semiancho) / max(self.ancho_cara - self.semiancho, 1e-3), 0, 1)
        z_frontera = self.z_labios + lat * (self.pivote[2] - self.z_labios)
        banda = 0.0015 + 0.02 * lat
        w = smooth(z_frontera + banda, z_frontera - banda, p[:, 2])
        w *= smooth(self.menton[2] - 0.07, self.menton[2] - 0.03, p[:, 2])  # cuello
        w *= smooth(self.pivote[1] + 0.02, self.pivote[1] - 0.01, p[:, 1])  # detrás de la articulación
        return w

    def deformar(self, p, r):
        q = p.copy()
        wb = self.peso_boca(p)
        dx = p[:, 0] - self.centro[0]
        debajo = smooth(self.z_labios + 0.001, self.z_labios - 0.001, p[:, 2])
        encima = 1 - debajo
        if r.get("estirar"):
            s = r["estirar"]
            q[:, 0] += s * 0.25 * dx * wb
            q[:, 1] += s * 0.004 * wb * np.clip(np.abs(dx) / self.semiancho, 0, 1)
        if r.get("redondear"):
            s = r["redondear"]
            q[:, 0] -= s * 0.40 * dx * wb
            q[:, 1] -= s * 0.008 * wb
        if r.get("abrir_sup"):
            q[:, 2] += r["abrir_sup"] * 0.002 * wb * encima
        if r.get("presionar"):
            s = r["presionar"]
            q[:, 2] += s * 0.0015 * wb * debajo - s * 0.0010 * wb * encima
            q[:, 1] += s * 0.0020 * wb
        if r.get("fv"):
            s = r["fv"]
            q[:, 2] += s * 0.0040 * wb * debajo
            q[:, 1] += s * 0.0040 * wb * debajo
        th = math.radians(r.get("theta", 0))
        if th:
            rel = q - self.pivote
            c, s_ = math.cos(th), math.sin(th)
            rot = np.c_[rel[:, 0], rel[:, 1] * c - rel[:, 2] * s_, rel[:, 1] * s_ + rel[:, 2] * c] + self.pivote
            q += self.peso_mandibula(p)[:, None] * (rot - q)
        return q


def main():
    args = comun.args_script()
    perfil = json.load(open(os.path.abspath(args[0]))) if args and not args[0].startswith("--") else {}
    if "--posiciones" in args:
        lm = {int(k): v for k, v in json.load(open(args[args.index("--posiciones") + 1])).items()}
        mallas = [o for o in bpy.data.objects if o.type == "MESH"]
    else:
        base = comun.malla_base()
        lm = {k: list(v) for k, v in comun.landmarks_mundo(base, comun.cargar_mapa_landmarks()).items()}
        # Solo piel, dientes, lengua y vello facial: la ropa (cuello del polo) y el cabello no siguen la mandíbula
        mallas = [o for o in comun.mallas_del_personaje(base)
                  if o is base or any(s in o.name.lower() for s in ("teeth", "tongue", "beard", "mustache", "barba"))]
    boca = Boca(lm)
    print(f"[boca] semiancho {boca.semiancho * 100:.1f} cm, pivote mandíbula {np.round(boca.pivote, 3)}")

    for obj in mallas:
        keys = obj.data.shape_keys
        base_co = comun.coords_mundo(obj, keys.key_blocks[0] if keys else None)
        resultados = {n: boca.deformar(base_co, r) for n, r in RECETAS.items()}
        mx = max(float(np.abs(q - base_co).max()) for q in resultados.values())
        if mx < 1e-5:
            continue
        if not keys:
            obj.shape_key_add(name="Basis", from_mix=False)
        for nombre, q in resultados.items():
            kb = obj.data.shape_keys.key_blocks.get(nombre) or obj.shape_key_add(name=nombre, from_mix=False)
            kb.data.foreach_set("co", comun.mundo_a_local(obj, q).astype(np.float32).ravel())
            kb.value = 0.0
        print(f"  {obj.name}: {len(RECETAS)} visemas (desplazamiento máx. {mx * 1000:.1f} mm)")

    if perfil:
        salida = os.path.join(os.path.dirname(os.path.abspath(args[0])), f"{perfil['clave']}_04_visemas.blend")
        bpy.ops.wm.save_as_mainfile(filepath=salida)
        print(f"[OK] {salida}")


if __name__ == "__main__":
    main()
