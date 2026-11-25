"""Paso 6 — Reutilizar los clips idle / walk / turn / react / sit del avatar actual en el rig nuevo de MPFB.

    blender -b data/avatares/joserh/joserh_04_visemas.blend -P tools/avatares_mpfb/retarget_clips.py \
        -- data/avatares/joserh/perfil.json

El GLB de origen (perfil["clips_origen"], p. ej. assets/avatars/joserh_real.glb) solo se LEE: se importa en
memoria, se muestrean sus acciones y sus objetos se borran de la escena antes de guardar.

Retargeting por orientación en espacio mundo, hueso a hueso según MAPA (o perfil["mapa_huesos"]):
    R_dest(t) = R_orig(t) · R_orig_reposo⁻¹ · Q_alinear · R_dest_reposo
donde Q_alinear lleva la dirección de reposo del hueso destino a la del origen, de modo que funciona aunque
un rig esté en pose A y el otro en pose T. La pelvis copia además la traslación, escalada por la razón de
alturas de pelvis. Huesos destino sin pareja (spine_02, dedos, 'root') se quedan en reposo.
Guarda <clave>_05_clips.blend.
"""
import json
import math
import os
import sys

import bpy
from mathutils import Matrix, Quaternion, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import comun  # noqa: E402

# Rig de 23 huesos de Personajes_UNT -> rig 'game_engine' de MPFB (nombres estilo Unreal). Verificar con la
# lista que imprime el script; cualquier diferencia se corrige con "mapa_huesos" en el perfil.
MAPA = {
    "pelvis": "pelvis", "spine": "spine_01", "chest": "spine_03", "neck": "neck_01", "head": "head",
    "clavicle.L": "clavicle_l", "upper_arm.L": "upperarm_l", "forearm.L": "lowerarm_l", "hand.L": "hand_l",
    "clavicle.R": "clavicle_r", "upper_arm.R": "upperarm_r", "forearm.R": "lowerarm_r", "hand.R": "hand_r",
    "thigh.L": "thigh_l", "shin.L": "calf_l", "foot.L": "foot_l", "Toe_L": "ball_l",
    "thigh.R": "thigh_r", "shin.R": "calf_r", "foot.R": "foot_r", "Toe_R": "ball_r",
}
CLIPS = ("idle", "walk", "turn", "react", "sit")
# El clip 'sit' de Personajes_UNT dobla muslos y canillas con el signo adelante/atrás invertido (las rodillas
# quedan DETRÁS de la cadera; en el motor lo parcheaba Avatar::fixSitClip). Se refleja la rotación de esos huesos
# respecto del plano frontal; los pies conservan su orientación (dedos al frente).
ESPEJO_FRONTAL = {"sit": ("thigh.L", "thigh.R", "shin.L", "shin.R")}


def rot_mundo(arm, m):
    return (arm.matrix_world @ m).to_quaternion()


def main():
    perfil_path = os.path.abspath(comun.args_script()[0])
    perfil = json.load(open(perfil_path))
    origen = os.path.join(comun.RAIZ, perfil["clips_origen"])
    base = comun.malla_base()
    dest = comun.armature_de(base)
    if dest is None:
        raise SystemExit("La malla base no tiene armature (¿se ejecutó mpfb_crear_base.py con rig?)")

    antes = set(bpy.data.objects)
    acciones_antes = set(bpy.data.actions)
    bpy.ops.import_scene.gltf(filepath=origen)
    importados = [o for o in bpy.data.objects if o not in antes]
    src = next(o for o in importados if o.type == "ARMATURE")
    acciones = [a for a in bpy.data.actions if a not in acciones_antes]
    # El importador glTF deja cada animación también como pista NLA activa: si no se silencian, la pose
    # evaluada del origen es la mezcla de todos los clips y no el clip que se está muestreando.
    for pista in src.animation_data.nla_tracks:
        pista.mute = True

    mapa = {k: v for k, v in perfil.get("mapa_huesos", MAPA).items()
            if k in src.data.bones and v in dest.data.bones}
    faltan = sorted(set(perfil.get("mapa_huesos", MAPA).values()) - set(dest.data.bones.keys()))
    print(f"[rig destino] {len(dest.data.bones)} huesos; mapeados {len(mapa)}")
    if faltan:
        print(f"[AVISO] huesos destino inexistentes (corregir mapa_huesos): {faltan}\n"
              f"        huesos disponibles: {[b.name for b in dest.data.bones][:60]}")

    # Los rigs pueden mirar en sentidos opuestos (el GLB de Personajes_UNT mira a +Y, MPFB a -Y): F es el giro
    # alrededor de Z que lleva el eje lateral del origen (cadera izq. - der.) al del destino, y se aplica a todo
    # lo que se lee del origen. Sin él, una clavícula se copia girada 180° y el pecho se hunde.
    def lateral(arm, izq, der):
        return (arm.matrix_world @ arm.data.bones[izq].head_local) - (arm.matrix_world @ arm.data.bones[der].head_local)
    par = next((p for p in (("thigh.L", "thigh.R"), ("clavicle.L", "clavicle.R")) if all(x in mapa for x in p)))
    ls, ld = lateral(src, *par), lateral(dest, mapa[par[0]], mapa[par[1]])
    # giro explícito alrededor de Z (rotation_difference con vectores opuestos elige un eje arbitrario)
    giro = Quaternion((0, 0, 1), math.atan2(ld.y, ld.x) - math.atan2(ls.y, ls.x))
    print(f"[orientación] origen girado {giro.angle * 57.2958:.0f}° respecto del destino")

    def rot_src(m):
        return giro @ rot_mundo(src, m)

    # Reflexión respecto del plano frontal del destino (normal = eje adelante, perpendicular al lateral y a Z)
    adelante = Vector((0, 0, 1)).cross(ld.normalized()).normalized()
    refl = Matrix.Identity(3) - 2 * Matrix([[adelante[i] * adelante[j] for j in range(3)] for i in range(3)])

    def espejar(r, r_reposo):
        delta = (r @ r_reposo.inverted()).to_matrix()  # giro desde el reposo, en mundo
        return (refl @ delta @ refl).to_quaternion() @ r_reposo

    reposo_s = {s: rot_src(src.data.bones[s].matrix_local) for s in mapa}
    reposo_d = {d: rot_mundo(dest, dest.data.bones[d].matrix_local) for d in mapa.values()}
    alinear = {}
    for s, d in mapa.items():
        eje_s = giro @ (src.matrix_world.to_3x3() @ src.data.bones[s].matrix_local.to_3x3()).col[1].normalized()
        eje_d = (dest.matrix_world.to_3x3() @ dest.data.bones[d].matrix_local.to_3x3()).col[1].normalized()
        alinear[d] = eje_d.rotation_difference(eje_s)
    pel_s = src.matrix_world @ src.data.bones["pelvis"].head_local
    pel_d = dest.matrix_world @ dest.data.bones[mapa["pelvis"]].head_local
    razon = pel_d.z / max(pel_s.z, 1e-3)

    def profundidad(b):
        return len(b.parent_recursive)
    niveles = {}
    for s, d in mapa.items():
        niveles.setdefault(profundidad(dest.data.bones[d]), []).append((s, d))

    sc = bpy.context.scene
    dest.animation_data_create()
    inv_dest = dest.matrix_world.inverted()
    for pb in dest.pose.bones:
        pb.rotation_mode = "QUATERNION"

    nuevas = []
    for accion in acciones:
        clip = next((c for c in CLIPS if c in accion.name.lower()), None)
        if clip is None:
            continue
        src.animation_data.action = accion
        if hasattr(src.animation_data, "action_slot") and accion.slots:
            src.animation_data.action_slot = accion.slots[0]
        nueva = bpy.data.actions.new(clip)
        nueva.use_fake_user = True
        nuevas.append(nueva)
        dest.animation_data.action = nueva
        f0, f1 = (int(round(x)) for x in accion.frame_range)
        previo = {}
        for f in range(f0, f1 + 1):
            sc.frame_set(f)
            for nivel in sorted(niveles):
                for s, d in niveles[nivel]:
                    r_s = rot_src(src.pose.bones[s].matrix)
                    if s in ESPEJO_FRONTAL.get(clip, ()):
                        r_s = espejar(r_s, reposo_s[s])
                    r_d = r_s @ reposo_s[s].inverted() @ alinear[d] @ reposo_d[d]
                    pb = dest.pose.bones[d]
                    pos = (dest.matrix_world @ pb.head) if s != "pelvis" else \
                        pel_d + (giro @ ((src.matrix_world @ src.pose.bones[s].head) - pel_s)) * razon
                    pb.matrix = inv_dest @ Matrix.LocRotScale(pos, r_d, None)
                    pb.scale = (1, 1, 1)
                    if s != "pelvis":
                        pb.location = (0, 0, 0)
                    q = pb.rotation_quaternion.copy()
                    if d in previo and previo[d].dot(q) < 0:  # continuidad del hemisferio
                        q.negate()
                        pb.rotation_quaternion = q
                    previo[d] = q
                    pb.keyframe_insert("rotation_quaternion", frame=f)
                    if s == "pelvis":
                        pb.keyframe_insert("location", frame=f)
                bpy.context.view_layer.update()
        print(f"  clip '{clip}': {f1 - f0 + 1} fotogramas desde '{accion.name}'")

    for o in importados:
        bpy.data.objects.remove(o, do_unlink=True)
    for a in acciones:
        bpy.data.actions.remove(a)
    # Se crearon mientras existían las del origen ('idle' -> 'idle.001'): recuperar el nombre limpio
    for a in nuevas:
        a.name = a.name.split(".")[0]
    dest.animation_data.action = bpy.data.actions.get("idle")

    salida = os.path.join(os.path.dirname(perfil_path), f"{perfil['clave']}_05_clips.blend")
    bpy.ops.wm.save_as_mainfile(filepath=salida)
    print(f"[OK] {salida}")


if __name__ == "__main__":
    main()
