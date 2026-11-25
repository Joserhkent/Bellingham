"""Utilidades compartidas por los scripts de Blender del pipeline MPFB2 (se importan con bpy disponible).

Convenciones del pipeline:
- Unidades en metros, Z arriba, el personaje mira hacia -Y (convención de MPFB/MakeHuman en Blender).
- Landmarks faciales en convención iBUG-68 (0-16 contorno, 17-26 cejas, 27-35 nariz, 36-47 ojos, 48-67 boca).
- tools/avatares_mpfb/landmarks_mpfb.json guarda, una sola vez para todo el equipo, qué vértice de la malla
  base de MPFB corresponde a cada landmark (la topología de MPFB es la misma para cualquier humano).
"""
import json
import os
import sys

import bpy
import numpy as np
from mathutils import Vector

AQUI = os.path.dirname(os.path.abspath(__file__))
RAIZ = os.path.abspath(os.path.join(AQUI, "..", ".."))
MAPA_LANDMARKS = os.path.join(AQUI, "landmarks_mpfb.json")

# Subconjunto de iBUG-68 que se marca en la malla base: suficiente para ajustar proporciones y
# calibrar la proyección de fotos sin tener que marcar 68 vértices a mano.
LANDMARKS_CLAVE = [
    0, 4, 8, 12, 16,          # contorno: sien izq., mandíbula izq., mentón, mandíbula der., sien der.
    17, 21, 22, 26,           # extremos de las cejas
    27, 30, 31, 33, 35,       # puente, punta, aletas y base de la nariz
    36, 39, 42, 45,           # comisuras de los ojos
    48, 51, 54, 57, 62, 66,   # comisuras, labio superior/inferior externo e interno
]

# Nombres que el motor busca (src/voice/Visemes.cpp kMorphNames + Model.cpp s_visemeNames).
VISEMAS_MOTOR = ["viseme_rest", "viseme_A", "viseme_E", "viseme_I", "viseme_O", "viseme_U", "viseme_MBP", "viseme_FV"]


def args_script():
    """Argumentos después de '--' en `blender -b archivo.blend -P script.py -- ...`."""
    return sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []


def importar_mpfb():
    """Devuelve el paquete de MPFB2 instalado como extensión (Blender >= 4.2) o como addon clásico."""
    import addon_utils
    import importlib
    for nombre in ("bl_ext.blender_org.mpfb", "bl_ext.user_default.mpfb", "mpfb"):
        try:
            # MPFB inicializa su contexto (rutas, logs) en register(): hay que activarlo antes de usar servicios
            addon_utils.enable(nombre, default_set=True, persistent=True)
            return importlib.import_module(nombre), nombre
        except ImportError:
            continue
    raise SystemExit("MPFB2 no está instalado/activado en este Blender (ver README del pipeline, paso 0).")


def malla_base():
    """La malla base de MPFB (objeto con la propiedad de objeto que MPFB usa para marcarla)."""
    # MPFB nombra los proxies "<base>.<asset>" (joserh_cuerpo.short01) y la base sin punto; la base además
    # tiene el grupo de vértices de geometría auxiliar
    candidatas = [o for o in bpy.data.objects if o.type == "MESH" and (
        "HelperGeometry" in o.vertex_groups or o.name.endswith("_cuerpo") or o.name.lower().startswith("human"))]
    if not candidatas:
        raise SystemExit("No se encontró la malla base de MPFB (objeto 'Human' o con object_type=Basemesh)")
    return max(candidatas, key=lambda o: len(o.data.vertices))


def armature_de(obj):
    for m in obj.modifiers:
        if m.type == "ARMATURE" and m.object:
            return m.object
    return obj.parent if obj.parent and obj.parent.type == "ARMATURE" else None


def mallas_del_personaje(base):
    """Malla base + todos los proxies (ropa, cabello, cejas, pestañas, dientes, lengua, ojos)."""
    arm = armature_de(base)
    out = [base]
    for o in bpy.data.objects:
        if o is base or o.type != "MESH":
            continue
        if o.parent in (base, arm) or (arm and armature_de(o) is arm):
            out.append(o)
    return out


def cargar_mapa_landmarks():
    if not os.path.exists(MAPA_LANDMARKS):
        raise SystemExit(f"Falta {MAPA_LANDMARKS}: ejecutar antes marcar_landmarks.py (una sola vez)")
    with open(MAPA_LANDMARKS) as f:
        return {int(k): int(v) for k, v in json.load(f)["vertices"].items()}


def landmarks_mundo(base, mapa):
    """Posición en mundo (con la forma actual de la malla base) de cada landmark marcado."""
    mw = base.matrix_world
    return {k: mw @ base.data.vertices[v].co for k, v in mapa.items()}


def coords_mundo(obj, key_block=None):
    """Coordenadas en mundo (N, 3) de la base o de un shape key."""
    n = len(obj.data.vertices)
    co = np.empty(n * 3, dtype=np.float64)
    (key_block.data if key_block else obj.data.vertices).foreach_get("co", co)
    co = co.reshape(n, 3)
    m = np.array(obj.matrix_world)
    return co @ m[:3, :3].T + m[:3, 3]


def mundo_a_local(obj, pts):
    m = np.array(obj.matrix_world.inverted())
    return pts @ m[:3, :3].T + m[:3, 3]


def umeyama(src, dst):
    """Similitud (s, R, t) que minimiza ||dst - (s R src + t)||² (Umeyama 1991)."""
    mu_s, mu_d = src.mean(0), dst.mean(0)
    a, b = src - mu_s, dst - mu_d
    cov = b.T @ a / len(src)
    u, d, vt = np.linalg.svd(cov)
    s_ = np.eye(3)
    if np.linalg.det(u) * np.linalg.det(vt) < 0:
        s_[2, 2] = -1
    r = u @ s_ @ vt
    var = (a ** 2).sum() / len(src)
    s = np.trace(np.diag(d) @ s_) / var
    return s, r, mu_d - s * r @ mu_s


def foto_a_blender(xyz):
    """Píxeles de la foto (x der., y abajo, z hacia la cámara) -> ejes Blender (X der., Z arriba, -Y al frente)."""
    xyz = np.asarray(xyz, dtype=np.float64)
    return np.stack([xyz[:, 0], -xyz[:, 2], -xyz[:, 1]], axis=1)


def wendland(r):
    """Núcleo RBF Wendland C2 (soporte compacto en r=1, definido positivo en 3D)."""
    r = np.clip(r, 0.0, 1.0)
    return (1 - r) ** 4 * (4 * r + 1)
