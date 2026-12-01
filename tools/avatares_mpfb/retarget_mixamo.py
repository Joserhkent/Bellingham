"""Reemplaza los clips de un avatar (<clave>_real.glb) por capturas de movimiento de Mixamo.

    blender -b --factory-startup -P tools/avatares_mpfb/retarget_mixamo.py                 # los cinco
    blender -b --factory-startup -P tools/avatares_mpfb/retarget_mixamo.py -- arnold jean  # solo esos
    blender -b --factory-startup -P tools/avatares_mpfb/retarget_mixamo.py -- \
        entrada.glb salida.glb dir_mixamo                                                  # rutas explícitas

Por defecto lee data/avatares/originales/<clave>_real.glb (los GLB del equipo antes de este proceso, con su
manifiesto; data/avatares/ no se sube al repositorio, pero son los mismos del commit caf870d) y escribe
assets/avatars/<clave>_real.glb. Los clips se toman de data/mixamo/. Así el proceso siempre parte del original y
se puede repetir cuantas veces haga falta sin acumular cambios.

Motivo: los clips idle/walk/turn/react/sit originales se animaron a mano en el rig de 23 huesos de Personajes_UNT
(4-32 claves lineales, 5-7 huesos animados de 53; dedos, columna media, pies y cabeza quietos) y se veían robóticos.

Entrada: <dir_mixamo>/{idle,walk,turn,react,sit,run}.fbx descargados de mixamo.com (FBX Binary, Without Skin,
30 fps). No hace falta "In Place": el avance de la cadera se elimina aquí (se resta la tendencia lineal entre el
primer y el último fotograma, conservando el balanceo lateral y vertical) y se guarda como velocidad natural del
clip en el manifiesto, para que el motor ajuste el ritmo de la zancada a la velocidad real del agente.

Retargeting: el mismo método que retarget_clips.py (orientación en espacio mundo, hueso a hueso, con alineación de
la dirección de reposo, de modo que la pose T de Mixamo se traslada a la pose A del rig del equipo):
    R_dest(t) = R_orig(t) · R_orig_reposo⁻¹ · Q_alinear · R_dest_reposo
La pelvis copia además la traslación, escalada por la razón de alturas de cadera.

Solo se LEEN los archivos de entrada; el GLB nuevo se escribe en la ruta de salida junto a su manifiesto.
"""
import json
import math
import os
import sys

import bpy
from mathutils import Matrix, Quaternion, Vector

CLIPS = ("idle", "walk", "turn", "react", "sit", "run", "stairs_up", "stairs_down")
# Escaleras: el motor ya sube y baja al agente por los peldaños; se quita el avance en las tres direcciones
ESCALERA = ("stairs_up", "stairs_down")
# Cadera fija en planta: "Looking Around" camina 0.79 m de un lado a otro; con el agente quieto el cuerpo se
# deslizaba sin pisar (al activar la alarma se veía "bugueado")
CADERA_FIJA = ("react",)
# "Descending Stairs" de Mixamo no es un ciclo: la cadera baja hacia los pies durante todo el clip (pie-cadera de
# -0.79 a -0.29 m) y termina en cuclillas. Bajar se hace con el ciclo de subir (que sí cierra: 3.6 cm) reproducido
# al revés; data/mixamo/stairs_down.fbx se conserva pero no se usa.
FUENTE = {"stairs_down": "stairs_up"}
INVERTIR = ("stairs_down",)
# Amplitud del braceo conservada (1 = la de la captura). Mixamo 'Walking' bracea amplio: la mano llegaba a 0.53 m
# por delante/detrás del eje del cuerpo y atravesaba muros y marcos, mientras la caja de colisión del integrante
# mide 0.36 m (PlayerCollision::avatarBodyRadius, test_avatar_pose). Cada rotación se acerca a la media del ciclo.
AMORTIGUAR_BRAZOS = {"walk": 0.8, "run": 0.8}
HUESOS_BRAZO = ("upper_arm.L", "forearm.L", "hand.L", "upper_arm.R", "forearm.R", "hand.R")
# Huesos que copian solo el movimiento de Mixamo respecto del reposo, sin alinear su dirección absoluta: columna,
# cuello y cabeza conservan la postura del personaje. Las clavículas NO: el reposo del rig del equipo es una pose A
# con los hombros abiertos; en modo solo-movimiento (50 % o en reposo) los brazos quedaban a 0.43-0.54 m del eje,
# fuera de la caja de colisión (0.36 m). Alineadas a Mixamo cuelgan a 0.35 m.
SOLO_MOVIMIENTO = ("spine", "spine_02", "chest", "neck", "head")
# Clips que se reproducen en bucle: se fuerza que el último fotograma coincida con el primero
BUCLE = ("idle", "walk", "run", "sit", "stairs_up", "stairs_down")

_LADO = {"Left": ("L", "l"), "Right": ("R", "r")}


def mapa_huesos():
    m = {"Hips": "pelvis", "Spine": "spine", "Spine1": "spine_02", "Spine2": "chest", "Neck": "neck", "Head": "head"}
    for lado, (s, c) in _LADO.items():
        m.update({
            f"{lado}Shoulder": f"clavicle.{s}", f"{lado}Arm": f"upper_arm.{s}", f"{lado}ForeArm": f"forearm.{s}",
            f"{lado}Hand": f"hand.{s}", f"{lado}UpLeg": f"thigh.{s}", f"{lado}Leg": f"shin.{s}",
            f"{lado}Foot": f"foot.{s}", f"{lado}ToeBase": f"Toe_{s}",
        })
        for dedo, nombre in (("Thumb", "thumb"), ("Index", "index"), ("Middle", "middle"), ("Ring", "ring"), ("Pinky", "pinky")):
            for i in (1, 2, 3):
                m[f"{lado}Hand{dedo}{i}"] = f"{nombre}_0{i}_{c}"
    return {f"mixamorig:{k}": v for k, v in m.items()}


def rot_mundo(arm, m):
    return (arm.matrix_world @ m).to_quaternion()


def lateral(arm, izq, der):
    return (arm.matrix_world @ arm.data.bones[izq].head_local) - (arm.matrix_world @ arm.data.bones[der].head_local)


def acciones_de(obj):
    """Acción activa (o la única asignada) de un armature importado."""
    if obj.animation_data and obj.animation_data.action:
        return obj.animation_data.action
    return None


def curvas(accion):
    """F-curves de una acción (API por capas de Blender 4.4+ o la clásica)."""
    out = []
    for capa in getattr(accion, "layers", []) or []:
        for tira in capa.strips:
            for cb in tira.channelbags:
                out += list(cb.fcurves)
    return out or list(getattr(accion, "fcurves", []))


def escalar_desde_reposo(accion, huesos, factor):
    """q' = slerp(identidad, q, factor): reduce el giro de cada hueso respecto de su pose de reposo."""
    fcs = curvas(accion)
    for hueso in huesos:
        ruta = f'pose.bones["{hueso}"].rotation_quaternion'
        comp = sorted((fc for fc in fcs if fc.data_path == ruta), key=lambda fc: fc.array_index)
        if len(comp) != 4:
            continue
        for i in range(len(comp[0].keyframe_points)):
            q = Quaternion([comp[c].keyframe_points[i].co[1] for c in range(4)])
            r = Quaternion().slerp(q if q.w >= 0 else -q, factor)
            for c in range(4):
                comp[c].keyframe_points[i].co[1] = r[c]
        for fc in comp:
            fc.update()


def cabeza_neutra(accion, factor, huesos=("neck", "head")):
    """Acerca cuello y cabeza al reposo del personaje: q' = slerp(identidad, q, factor). En el ciclo de escalera la
    cabeza de Mixamo mira hacia arriba (subiendo) y, invertido para bajar, parecía mirar al techo."""
    fcs = curvas(accion)
    for hueso in huesos:
        ruta = f'pose.bones["{hueso}"].rotation_quaternion'
        comp = sorted((fc for fc in fcs if fc.data_path == ruta), key=lambda fc: fc.array_index)
        if len(comp) != 4:
            continue
        ident = Quaternion((1, 0, 0, 0))
        for i in range(len(comp[0].keyframe_points)):
            q = Quaternion([comp[c].keyframe_points[i].co[1] for c in range(4)])
            r = ident.slerp(q if q.dot(ident) >= 0 else -q, factor)
            for c in range(4):
                comp[c].keyframe_points[i].co[1] = r[c]
        for fc in comp:
            fc.update()


def amortiguar(accion, factor):
    """Reduce la amplitud del braceo: q' = slerp(q_media, q, factor) en cada clave de los huesos del brazo."""
    fcs = curvas(accion)
    for hueso in HUESOS_BRAZO:
        ruta = f'pose.bones["{hueso}"].rotation_quaternion'
        comp = sorted((fc for fc in fcs if fc.data_path == ruta), key=lambda fc: fc.array_index)
        if len(comp) != 4:
            continue
        n = len(comp[0].keyframe_points)
        qs = [Quaternion([comp[c].keyframe_points[i].co[1] for c in range(4)]) for i in range(n)]
        media = Quaternion((0, 0, 0, 0))
        for q in qs:
            media = media + (q if q.dot(qs[0]) >= 0 else -q)
        media.normalize()
        for i, q in enumerate(qs):
            r = media.slerp(q if q.dot(media) >= 0 else -q, factor)
            for c in range(4):
                comp[c].keyframe_points[i].co[1] = r[c]
        for fc in comp:
            fc.update()


def retarget(dest, fbx, clip, sc):
    antes_obj, antes_act = set(bpy.data.objects), set(bpy.data.actions)
    bpy.ops.import_scene.fbx(filepath=fbx, automatic_bone_orientation=False)
    nuevos = [o for o in bpy.data.objects if o not in antes_obj]
    src = next(o for o in nuevos if o.type == "ARMATURE")
    accion = acciones_de(src) or next(a for a in bpy.data.actions if a not in antes_act)

    mapa = {s: d for s, d in mapa_huesos().items() if s in src.data.bones and d in dest.data.bones}
    faltan = sorted(set(mapa_huesos().values()) - set(dest.data.bones.keys()))
    if faltan:
        print(f"[aviso] huesos destino inexistentes: {faltan}")

    ls = lateral(src, "mixamorig:LeftUpLeg", "mixamorig:RightUpLeg")
    ld = lateral(dest, "thigh.L", "thigh.R")
    giro = Quaternion((0, 0, 1), math.atan2(ld.y, ld.x) - math.atan2(ls.y, ls.x))

    def rot_src(m):
        return giro @ rot_mundo(src, m)

    reposo_s = {s: rot_src(src.data.bones[s].matrix_local) for s in mapa}
    reposo_d = {d: rot_mundo(dest, dest.data.bones[d].matrix_local) for d in mapa.values()}
    alinear = {}
    for s, d in mapa.items():
        eje_s = giro @ (src.matrix_world.to_3x3() @ src.data.bones[s].matrix_local.to_3x3()).col[1].normalized()
        eje_d = (dest.matrix_world.to_3x3() @ dest.data.bones[d].matrix_local.to_3x3()).col[1].normalized()
        # Columna, cuello y cabeza: solo el movimiento respecto del reposo (sin alinear la dirección), para conservar
        # la curvatura del personaje (el cuello de FaceBuilder va 22° hacia adelante; copiar la dirección vertical
        # de Mixamo echaba la cabeza atrás y la nuca salía del polo como un bloque)
        alinear[d] = Quaternion() if d in SOLO_MOVIMIENTO else eje_d.rotation_difference(eje_s)

    pel_s = src.matrix_world @ src.data.bones["mixamorig:Hips"].head_local
    pel_d = dest.matrix_world @ dest.data.bones["pelvis"].head_local
    razon = pel_d.z / max(pel_s.z, 1e-3)

    niveles = {}
    for s, d in mapa.items():
        niveles.setdefault(len(dest.data.bones[d].parent_recursive), []).append((s, d))

    f0, f1 = (int(round(x)) for x in accion.frame_range)
    src.animation_data.action = accion
    if hasattr(src.animation_data, "action_slot") and getattr(accion, "slots", None):
        src.animation_data.action_slot = accion.slots[0]

    # Trayectoria de la cadera en el destino (mundo), para quitar el avance (tendencia lineal) y medir la velocidad
    tray = []
    for f in range(f0, f1 + 1):
        sc.frame_set(f)
        tray.append(giro @ ((src.matrix_world @ src.pose.bones["mixamorig:Hips"].head) - pel_s) * razon)
    avance = tray[-1] - tray[0]
    n = len(tray) - 1
    duracion = n / sc.render.fps
    velocidad = Vector((avance.x, avance.y, 0)).length / duracion if duracion > 0 else 0.0
    # Centro horizontal medio de la cadera (sin la tendencia): en los clips de pie se lleva al eje del agente,
    # para que el cuerpo no vaya adelantado respecto de la posición que calcula la simulación. 'sit' conserva su
    # posición: el motor la usa para apoyar la cadera en el asiento.
    centro = Vector((0, 0, 0))
    if clip != "sit":
        for k, p in enumerate(tray):
            centro += Vector((p.x, p.y, 0)) - Vector((avance.x, avance.y, 0)) * (k / max(n, 1))
        centro /= len(tray)
    # tendencia a quitar: horizontal (todos) y también vertical en las escaleras
    tendencia = Vector((avance.x, avance.y, avance.z if clip in ESCALERA else 0.0))
    if clip in ESCALERA:
        # altura media de la cadera a la de reposo: el clip de bajar de Mixamo empieza arriba y termina abajo y,
        # sin la pendiente, la cadera quedaba 30 cm baja (en cuclillas); el de subir, 21 cm alta
        zmedia = sum(p.z - avance.z * (k / max(n, 1)) for k, p in enumerate(tray)) / len(tray)
        centro = Vector((centro.x, centro.y, zmedia))

    for pb in dest.pose.bones:
        pb.rotation_mode = "QUATERNION"
    inv_dest = dest.matrix_world.inverted()

    nueva = bpy.data.actions.new(clip + "__nuevo")
    nueva.use_fake_user = True
    dest.animation_data.action = nueva
    previo = {}
    for i, f in enumerate(range(f0, f1 + 1)):
        sc.frame_set(f)
        # En bucles, el último fotograma repite exactamente el primero
        g = f0 if (clip in BUCLE and f == f1) else f
        if g != f:
            sc.frame_set(g)
        k = 0 if g != f else i
        desplaz = tray[k] - tendencia * (k / max(n, 1)) - centro
        if clip in CADERA_FIJA:
            desplaz = Vector((0.0, 0.0, desplaz.z))
        for nivel in sorted(niveles):
            for s, d in niveles[nivel]:
                r_s = rot_src(src.pose.bones[s].matrix)
                r_d = r_s @ reposo_s[s].inverted() @ alinear[d] @ reposo_d[d]
                pb = dest.pose.bones[d]
                pos = pel_d + desplaz if d == "pelvis" else dest.matrix_world @ pb.head
                pb.matrix = inv_dest @ Matrix.LocRotScale(pos, r_d, None)
                pb.scale = (1, 1, 1)
                if d != "pelvis":
                    pb.location = (0, 0, 0)
                q = pb.rotation_quaternion.copy()
                if d in previo and previo[d].dot(q) < 0:
                    q.negate()
                    pb.rotation_quaternion = q
                previo[d] = q
                cuadro = (f1 - f) if clip in INVERTIR else (f - f0)
                pb.keyframe_insert("rotation_quaternion", frame=cuadro)
                if d == "pelvis":
                    pb.keyframe_insert("location", frame=cuadro)
            bpy.context.view_layer.update()

    if clip in AMORTIGUAR_BRAZOS:
        amortiguar(nueva, AMORTIGUAR_BRAZOS[clip])
    if clip in ESCALERA:
        cabeza_neutra(nueva, 0.2)

    for o in nuevos:
        bpy.data.objects.remove(o, do_unlink=True)
    for a in [a for a in bpy.data.actions if a not in antes_act and a is not nueva]:
        bpy.data.actions.remove(a)
    print(f"  {clip}: {n + 1} fotogramas, {len(mapa)} huesos, avance {avance.length:.2f} m -> {velocidad:.2f} m/s, "
          f"cadera centrada {centro.length:.3f} m")
    return nueva, velocidad


def suave(a, b, x):
    """smoothstep: 0 si x <= a, 1 si x >= b."""
    t = min(max((x - a) / (b - a), 0.0), 1.0)
    return t * t * (3 - 2 * t)


AJUSTES = {
    # Arnold: el cuello de FaceBuilder baja recto desde las esquinas de la mandíbula (tan ancho como ella) y se
    # veía como un tubo; Jean, la referencia, lo tiene más angosto que la mandíbula. El borde del polo de Arnold
    # queda 3.5-5.5 cm por dentro de la piel del cuello, así que afinarlo no deja ver el interior del polo.
    "arnold": {"cuello_ancho": 0.82},
}


def afinar_cuello_visible(clave):
    """Estrecha el cuello visible (entre el cuello del polo y el mentón) según AJUSTES[clave]['cuello_ancho'].

    Factor completo de lado a lado (X) y la mitad de adelante atrás (Y), con fundido suave a 1 en los 2.5 cm bajo
    el mentón para no tocar la cara ni la mandíbula de los visemas. Se aplica igual a las shape keys.
    """
    f = AJUSTES.get(clave, {}).get("cuello_ancho")
    if not f:
        return
    cab = next((o for o in bpy.data.objects if o.type == "MESH" and "Cabeza" in o.name), None)
    arm = next((o for o in bpy.data.objects if o.type == "ARMATURE"), None)
    if cab is None or arm is None:
        return
    eje = arm.matrix_world @ arm.data.bones["neck"].head_local
    mw, inv = cab.matrix_world, cab.matrix_world.inverted()
    m3 = mw.to_3x3()
    base = [mw @ v.co for v in cab.data.vertices]
    normales = [(m3 @ v.normal).normalized() for v in cab.data.vertices]
    menton = min(p.z for p, n in zip(base, normales)
                 if abs(p.x - eje.x) < 0.015 and p.y > eje.y and n.y > 0.6 and p.z > eje.z)
    z_alto = menton - 0.005
    desplaz = {}
    for i, p in enumerate(base):
        if p.z >= z_alto or p.z < eje.z - 0.15:
            continue
        w = 1.0 - suave(z_alto - 0.025, z_alto, p.z)
        fx = 1.0 - w * (1.0 - f)
        fy = 1.0 - w * (1.0 - f) * 0.5
        nuevo = Vector((eje.x + (p.x - eje.x) * fx, eje.y + (p.y - eje.y) * fy, p.z))
        desplaz[i] = inv.to_3x3() @ (nuevo - p)
    for i, dv in desplaz.items():
        cab.data.vertices[i].co += dv
    if cab.data.shape_keys:
        for kb in cab.data.shape_keys.key_blocks:
            for i, dv in desplaz.items():
                kb.data[i].co += dv
    print(f"  cuello: {clave}: cuello visible afinado a {f:.2f} de ancho ({len(desplaz)} vértices)")


def pesos_cuerpo_a_polo(radio_max=0.22, bajo_cuello=0.22):
    """Copia al polo los pesos del vértice más cercano del cuerpo en hombros, trapecio, espalda alta y cuello.

    Equivale a Data Transfer > Vertex Groups (cara más cercana): con los mismos pesos, tela y piel se deforman
    igual durante las animaciones y la piel no atraviesa el polo al mover hombros y cabeza.
    """
    from mathutils.kdtree import KDTree
    mallas = [o for o in bpy.data.objects if o.type == "MESH"]
    cuerpo = next((o for o in mallas if "Cuerpo" in o.name), None)
    polo = next((o for o in mallas if "Polo" in o.name), None)
    arm = next((o for o in bpy.data.objects if o.type == "ARMATURE"), None)
    if cuerpo is None or polo is None or arm is None:
        return
    eje = arm.matrix_world @ arm.data.bones["neck"].head_local
    cm = cuerpo.matrix_world
    kd = KDTree(len(cuerpo.data.vertices))
    for v in cuerpo.data.vertices:
        kd.insert(cm @ v.co, v.index)
    kd.balance()
    gc = {g.index: g.name for g in cuerpo.vertex_groups}
    grupos = {g.name: g for g in polo.vertex_groups}
    n = 0
    for v in polo.data.vertices:
        p = polo.matrix_world @ v.co
        if p.z < eje.z - bajo_cuello or math.hypot(p.x - eje.x, p.y - eje.y) > radio_max:
            continue
        _, j, d = kd.find(p)
        if d > 0.05:
            continue
        pesos = {gc[g.group]: g.weight for g in cuerpo.data.vertices[j].groups if g.weight > 1e-4}
        if not pesos:
            continue
        for g in list(v.groups):
            polo.vertex_groups[g.group].remove([v.index])
        for nombre, w in pesos.items():
            if nombre not in grupos:
                grupos[nombre] = polo.vertex_groups.new(name=nombre)
            grupos[nombre].add([v.index], w, "REPLACE")
        n += 1
    print(f"  cuello: {n} vértices del polo con los pesos del cuerpo (hombros y cuello)")


def retraer_piel(dentro=0.010, alcance=0.02, radio_max=0.25, bajo_cuello=0.30):
    """Empuja hacia adentro la piel del cuerpo que queda bajo el polo o a menos de 'dentro' de la tela.

    En hombros, trapecio, espalda alta y pecho, cada vértice del cuerpo cercano a la tela se lleva a lo largo de su
    normal hacia adentro hasta quedar 'dentro' metros bajo la superficie del polo, para que nunca asome por encima.
    """
    from mathutils.bvhtree import BVHTree
    mallas = [o for o in bpy.data.objects if o.type == "MESH"]
    cuerpo = next((o for o in mallas if "Cuerpo" in o.name), None)
    polo = next((o for o in mallas if "Polo" in o.name), None)
    arm = next((o for o in bpy.data.objects if o.type == "ARMATURE"), None)
    if cuerpo is None or polo is None or arm is None:
        return
    eje = arm.matrix_world @ arm.data.bones["neck"].head_local
    pm = polo.matrix_world
    arbol = BVHTree.FromPolygons([pm @ v.co for v in polo.data.vertices], [tuple(f.vertices) for f in polo.data.polygons])
    cm, inv = cuerpo.matrix_world, cuerpo.matrix_world.inverted()
    m3 = cm.to_3x3()
    n = 0
    for v in cuerpo.data.vertices:
        p = cm @ v.co
        if p.z < eje.z - bajo_cuello or math.hypot(p.x - eje.x, p.y - eje.y) > radio_max:
            continue
        q, _, _, d = arbol.find_nearest(p, alcance)
        if q is None:
            continue
        nrm = (m3 @ v.normal).normalized()
        # distancia de la piel a la tela medida hacia afuera de la piel (>0: la tela está por fuera)
        holgura = (q - p).dot(nrm)
        if holgura >= dentro:
            continue
        v.co = inv @ (p - nrm * (dentro - holgura))
        n += 1
    print(f"  cuello: {n} vértices del cuerpo retraídos bajo el polo")


def ajustar_a_polo(holgura=0.010, fundido=0.04, ancho=0.12):
    """La piel de la cabeza no puede quedar por fuera de la tela, ni por detrás (nuca) ni por delante (pecho).

    Medido en franjas de 1 cm de alto y 2 cm de ancho: en Joserh la nuca sobresalía 2 cm por detrás del polo a la
    altura del cuello y bajaba 8 cm por la espalda, así que la tela quedaba metida dentro del cuello y el polo
    parecía escotado. En Jean (la referencia) la nuca termina 2 cm bajo el cuello del polo y queda dentro de la tela.
    Cada vértice de la cabeza por detrás (o por delante) del eje del cuello se acerca en Y hasta 'holgura' por dentro
    de la superficie del polo de su franja; por encima del borde del polo el ajuste se funde en 'fundido' metros. Se
    aplica igual a las shape keys.
    """
    mallas = [o for o in bpy.data.objects if o.type == "MESH"]
    cab = next((o for o in mallas if "Cabeza" in o.name), None)
    polo = next((o for o in mallas if "Polo" in o.name), None)
    arm = next((o for o in bpy.data.objects if o.type == "ARMATURE"), None)
    if cab is None or polo is None or arm is None:
        return
    e = arm.matrix_world @ arm.data.bones["neck"].head_local
    tras, frente, tope = {}, {}, {}
    for v in polo.data.vertices:
        q = polo.matrix_world @ v.co
        if abs(q.x - e.x) > ancho + 0.03 or q.z < e.z - 0.20:
            continue
        kx, kz = round((q.x - e.x) / 0.02), round((q.z - e.z) / 0.01)
        if q.y < e.y:
            tras[kx, kz] = min(tras.get((kx, kz), 9.0), q.y)
        else:
            frente[kx, kz] = max(frente.get((kx, kz), -9.0), q.y)
        tope[kx] = max(tope.get(kx, -9.0), q.z)
    mw, inv = cab.matrix_world, cab.matrix_world.inverted()
    desplaz = {}
    for v in cab.data.vertices:
        p = mw @ v.co
        if abs(p.x - e.x) > ancho:
            continue
        kx = round((p.x - e.x) / 0.02)
        if kx not in tope or p.z > tope[kx] + fundido:
            continue
        kz = round((p.z - e.z) / 0.01)
        w = 1.0 if p.z <= tope[kx] else 1.0 - suave(tope[kx], tope[kx] + fundido, p.z)
        # superficie del polo en la franja (o la más alta disponible por encima del borde)
        k = kz
        while (kx, k) not in (tras if p.y < e.y else frente) and k > kz - 25:
            k -= 1
        tabla = tras if p.y < e.y else frente
        if (kx, k) not in tabla:
            continue
        if p.y < e.y:
            limite = tabla[kx, k] + holgura
            dy = max(0.0, limite - p.y)
        else:
            limite = tabla[kx, k] - holgura
            dy = min(0.0, limite - p.y)
        if abs(dy) < 1e-5:
            continue
        desplaz[v.index] = dy * w
    # Suavizado del desplazamiento sobre la malla (las franjas de 2 cm dejaban escalones que se veían como rayas
    # verticales en el cuello): promedio con los vecinos, sin bajar del ajuste mínimo en la zona bajo la tela.
    vecinos = [[] for _ in cab.data.vertices]
    for ed in cab.data.edges:
        a_, b_ = ed.vertices
        vecinos[a_].append(b_)
        vecinos[b_].append(a_)
    campo = dict(desplaz)
    for _ in range(12):
        zona = set(campo) | {j for i in campo for j in vecinos[i]}
        nuevo = {}
        for i in zona:
            vals = [campo.get(j, 0.0) for j in vecinos[i]] + [campo.get(i, 0.0)]
            m = sum(vals) / len(vals)
            base = desplaz.get(i, 0.0)
            # no se pierde lo necesario para quedar dentro de la tela (mismo signo, al menos el 80 %)
            nuevo[i] = max(m, 0.8 * base) if base > 0 else min(m, 0.8 * base) if base < 0 else m
        campo = {i: d for i, d in nuevo.items() if abs(d) > 1e-5}
    m3i = inv.to_3x3()
    for i, dy in campo.items():
        dv = m3i @ Vector((0.0, dy, 0.0))
        cab.data.vertices[i].co += dv
        if cab.data.shape_keys:
            for kb in cab.data.shape_keys.key_blocks:
                kb.data[i].co += dv
    print(f"  cuello: {len(campo)} vértices de nuca/pecho de la cabeza llevados dentro de la tela (suavizado)")


def meter_babero(dentro=0.010, transicion=0.015, sectores=36, recorte=0.02, lejos_borde=0.015):
    """Mete bajo el polo la parte de la cabeza (FaceBuilder) que queda por debajo del cuello del polo.

    La cabeza trae un "babero" de piel que baja por la espalda y el pecho y queda POR FUERA de la tela: en Joserh
    cubría media espalda (el polo parecía escotado) y en Arnold el pecho (cuello largo y cuadrado). Jean, la
    referencia, apenas tiene babero. Se mide la línea del cuello del polo alrededor del cuello (altura y radio del
    borde en cada sector de 10°, envolvente superior suavizada). Cada vértice de la cabeza por debajo de esa línea se
    lleva en dirección radial (hacia el eje del cuello) hasta 'dentro' metros por dentro de la tela; en una franja de
    'transicion' por encima, el cuello entra gradualmente hasta el radio del borde, sin escalones ni tiras. Solo
    se mueve hacia el eje (nunca hacia fuera) y las shape keys reciben el mismo desplazamiento. No se borra geometría.
    """
    import bmesh
    from mathutils.bvhtree import BVHTree
    mallas = [o for o in bpy.data.objects if o.type == "MESH"]
    cab = next((o for o in mallas if "Cabeza" in o.name), None)
    polo = next((o for o in mallas if "Polo" in o.name), None)
    arm = next((o for o in bpy.data.objects if o.type == "ARMATURE"), None)
    if cab is None or polo is None or arm is None or "neck" not in arm.data.bones:
        return
    eje = arm.matrix_world @ arm.data.bones["neck"].head_local
    pm = polo.matrix_world
    verts = [pm @ v.co for v in polo.data.vertices]
    arbol = BVHTree.FromPolygons(verts, [tuple(f.vertices) for f in polo.data.polygons])

    def angulo(p):
        return math.atan2(p.x - eje.x, p.y - eje.y)

    def radio(p):
        return math.hypot(p.x - eje.x, p.y - eje.y)

    # Línea del cuello del polo: envolvente superior del borde abierto cercano al cuello
    bm = bmesh.new()
    bm.from_mesh(polo.data)
    borde = [pm @ v.co for v in bm.verts if v.is_boundary]
    bm.free()
    borde = [q for q in borde if radio(q) < 0.17 and q.z > eje.z - 0.20]
    paso = 2 * math.pi / sectores
    alto = [None] * sectores
    rad = [None] * sectores
    for q in borde:
        i = int((angulo(q) + math.pi) / paso) % sectores
        if alto[i] is None or q.z > alto[i]:
            alto[i], rad[i] = q.z, radio(q)
    if all(h is None for h in alto):
        return
    for _ in range(sectores):   # rellena sectores sin borde con el vecino
        for i in range(sectores):
            if alto[i] is None:
                j = next((k for k in (i - 1, (i + 1) % sectores) if alto[k] is not None), None)
                if j is not None:
                    alto[i], rad[i] = alto[j], rad[j]
    alto = [(alto[i - 1] + 2 * alto[i] + alto[(i + 1) % sectores]) / 4 for i in range(sectores)]
    rad = [(rad[i - 1] + 2 * rad[i] + rad[(i + 1) % sectores]) / 4 for i in range(sectores)]

    def linea(a):
        t = (a + math.pi) / paso - 0.5
        i0 = int(math.floor(t)) % sectores
        i1 = (i0 + 1) % sectores
        u = t - math.floor(t)
        return alto[i0] * (1 - u) + alto[i1] * u, rad[i0] * (1 - u) + rad[i1] * u

    mw, inv = cab.matrix_world, cab.matrix_world.inverted()
    desplaz = {}
    for v in cab.data.vertices:
        p = mw @ v.co
        r = radio(p)
        if r < 1e-4 or r > 0.30:
            continue
        h, r_borde = linea(angulo(p))
        if p.z > h + transicion:
            continue
        if p.z <= h:
            q, _, _, _ = arbol.find_nearest(p, 0.08)
            if q is None:
                continue
            r_obj = radio(q) - dentro
            w = 1.0
        else:
            r_obj = r_borde - dentro
            t = (p.z - h) / transicion
            w = 1.0 - t * t * (3 - 2 * t)
        r_nuevo = r - w * max(0.0, r - r_obj)
        if r_nuevo >= r - 1e-5:
            continue
        f = r_nuevo / r
        nuevo_p = Vector((eje.x + (p.x - eje.x) * f, eje.y + (p.y - eje.y) * f, p.z))
        desplaz[v.index] = inv.to_3x3() @ (nuevo_p - p)
    for i, dv in desplaz.items():
        cab.data.vertices[i].co += dv
    if cab.data.shape_keys:
        for kb in cab.data.shape_keys.key_blocks:
            for i, dv in desplaz.items():
                kb.data[i].co += dv
    # Lo que queda bajo la tela debe deformarse igual que ella: copia los pesos del vértice del polo más cercano
    # (antes seguía al hueso del cuello y el polo al pecho; al moverse se separaban y la piel atravesaba la tela).
    from mathutils.kdtree import KDTree
    kd = KDTree(len(polo.data.vertices))
    for v in polo.data.vertices:
        kd.insert(pm @ v.co, v.index)
    kd.balance()
    gp = {g.index: g.name for g in polo.vertex_groups}
    grupos = {g.name: g for g in cab.vertex_groups}
    copiados = 0
    for v in cab.data.vertices:
        p = mw @ v.co
        if radio(p) < 1e-4 or radio(p) > 0.30:
            continue
        h, _ = linea(angulo(p))
        if p.z > h:
            continue
        _, j, d = kd.find(p)
        if d > 0.05:
            continue
        pesos = {gp[g.group]: g.weight for g in polo.data.vertices[j].groups if g.weight > 1e-4}
        if not pesos:
            continue
        for g in list(v.groups):
            cab.vertex_groups[g.group].remove([v.index])
        for nombre, w in pesos.items():
            if nombre not in grupos:
                grupos[nombre] = cab.vertex_groups.new(name=nombre)
            grupos[nombre].add([v.index], w, "REPLACE")
        copiados += 1
    # Más de 'recorte' por debajo de la línea el babero queda totalmente bajo el polo (y, debajo, el cuerpo): se
    # elimina. Metido a pocos milímetros de la tela, al moverse atravesaba el polo donde cabeza y polo no se
    # deforman igual (pecho de Arnold).
    kd_borde = KDTree(len(borde))
    for i, q in enumerate(borde):
        kd_borde.insert(q, i)
    kd_borde.balance()
    bm = bmesh.new()
    bm.from_mesh(cab.data)
    hundido = set()
    for v in bm.verts:
        p = mw @ v.co
        if not 1e-4 < radio(p) < 0.30:
            continue
        if p.z < linea(angulo(p))[0] - recorte:
            hundido.add(v.index)
            continue
        # Sobre la tela del polo, lejos del borde del cuello (espalda de Joserh): ahí solo debe verse la tela
        q, _, _, d = arbol.find_nearest(p, 0.04)
        if q is not None and kd_borde.find(q)[2] > lejos_borde:
            hundido.add(v.index)
    caras = [f for f in bm.faces if all(v.index in hundido for v in f.verts)]
    bmesh.ops.delete(bm, geom=caras, context="FACES_ONLY")
    sueltos = [v for v in bm.verts if not v.link_faces]
    bmesh.ops.delete(bm, geom=sueltos, context="VERTS")
    bm.to_mesh(cab.data)
    bm.free()
    cab.data.update()
    print(f"  cuello: {len(desplaz)} vértices de la cabeza metidos bajo el cuello del polo, "
          f"{len(caras)} caras del babero eliminadas bajo la tela, {copiados} con los pesos del polo")


def soldar_cuello(arm):
    """Unifica los pesos de la costura del cuello en todas las capas (cabeza FaceBuilder, cuerpo, ropa).

    Medido en los cinco GLB: el borde inferior de la cabeza (0-6 cm) iba 100 % al hueso 'neck', mientras el cuerpo y
    el polo a esa altura seguían a 'chest' y a 'upper_arm' (16-27 %), sin 'neck'. Al rotar el cuello la cabeza se
    despegaba del torso (faldón de piel sobre el polo) y al bracear se torcía la base del cuello. Aquí cada vértice
    de la zona recibe el mismo peso, función solo de su posición: neck = t, chest = 1 - t, con t subiendo de 0 a 1
    entre 2 cm por debajo y 6 cm por encima del borde de la cabeza. Fuera del cilindro del cuello (radio 0.10 m,
    fundido hasta 0.16 m) y por encima de la franja se conservan los pesos originales, de modo que hombros y cara
    no cambian. Cabello, dientes y lengua no se tocan.
    """
    cabeza = next((o for o in bpy.data.objects if o.type == "MESH" and "Cabeza" in o.name), None)
    if cabeza is None or "neck" not in arm.data.bones or "chest" not in arm.data.bones:
        print("[aviso] sin cabeza o sin huesos neck/chest: no se suelda el cuello")
        return
    z0 = min((cabeza.matrix_world @ v.co).z for v in cabeza.data.vertices)
    eje = arm.matrix_world @ arm.data.bones["neck"].head_local
    r_in, r_out = 0.10, 0.16
    z_lo, z_hi = z0 - 0.02, z0 + 0.06          # rampa chest -> neck
    z_min, z_max = z0 - 0.08, z0 + 0.10        # zona afectada (con fundido en los extremos)
    for o in bpy.data.objects:
        if o.type != "MESH" or any(k in o.name for k in ("Cabello", "Dientes", "Lengua")) or not o.vertex_groups:
            continue
        grupos = {g.name: g for g in o.vertex_groups}
        for nombre in ("neck", "chest"):
            if nombre not in grupos:
                grupos[nombre] = o.vertex_groups.new(name=nombre)
        nombres = {g.index: g.name for g in o.vertex_groups}
        tocados = 0
        for v in o.data.vertices:
            p = o.matrix_world @ v.co
            r = math.hypot(p.x - eje.x, p.y - eje.y)
            f = (1 - suave(r_in, r_out, r)) * suave(z_min, z_min + 0.03, p.z) * (1 - suave(z_max - 0.04, z_max, p.z))
            if f <= 1e-4:
                continue
            t = suave(z_lo, z_hi, p.z)
            orig = {nombres[g.group]: g.weight for g in v.groups}
            total = sum(orig.values()) or 1.0
            final = {k: w / total * (1 - f) for k, w in orig.items()}
            final["neck"] = final.get("neck", 0.0) + f * t
            final["chest"] = final.get("chest", 0.0) + f * (1 - t)
            # máximo 4 influencias (motor y exportador), renormalizadas
            mejores = sorted(final.items(), key=lambda kv: -kv[1])[:4]
            suma = sum(w for _, w in mejores) or 1.0
            for g in list(v.groups):
                o.vertex_groups[g.group].remove([v.index])
            for k, w in mejores:
                if w > 1e-4:
                    grupos[k].add([v.index], w / suma, "REPLACE")
            tocados += 1
        if tocados:
            print(f"  cuello: {o.name}: {tocados} vértices con pesos unificados")


RAIZ = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
CLAVES = ("joserh", "jean", "joaquin", "alex", "arnold")
DIR_ORIGINALES = os.path.join(RAIZ, "data", "avatares", "originales")
DIR_SALIDA = os.path.join(RAIZ, "assets", "avatars")
DIR_MIXAMO = os.path.join(RAIZ, "data", "mixamo")


def main():
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    if len(args) == 3 and args[0].lower().endswith(".glb"):
        trabajos = [tuple(os.path.abspath(a) for a in args)]
    else:
        claves = list(CLAVES) if not args or args == ["todos"] else [a.lower() for a in args]
        desconocidas = [c for c in claves if c not in CLAVES]
        if desconocidas:
            raise SystemExit(f"Claves desconocidas: {desconocidas}. Válidas: {', '.join(CLAVES)} o 'todos'")
        trabajos = [(os.path.join(DIR_ORIGINALES, f"{c}_real.glb"), os.path.join(DIR_SALIDA, f"{c}_real.glb"), DIR_MIXAMO)
                    for c in claves]
    for entrada, _, dir_mixamo in trabajos:
        if not os.path.exists(entrada):
            raise SystemExit(f"No existe el original {entrada}. Cópielo desde el commit caf870d "
                             f"(git show caf870d:assets/avatars/<clave>_real.glb) a {DIR_ORIGINALES}")
        if not os.path.isdir(dir_mixamo):
            raise SystemExit(f"No existe {dir_mixamo}: descargue los FBX de Mixamo (ver el encabezado del script)")
    for entrada, salida, dir_mixamo in trabajos:
        print(f"== {os.path.basename(entrada)}")
        procesar(entrada, salida, dir_mixamo)


def procesar(entrada, salida, dir_mixamo):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc = bpy.context.scene
    sc.render.fps = 30
    bpy.ops.import_scene.gltf(filepath=entrada)
    dest = next(o for o in bpy.data.objects if o.type == "ARMATURE")
    if dest.animation_data:
        for pista in dest.animation_data.nla_tracks:
            pista.mute = True
    else:
        dest.animation_data_create()

    # Malla residual sin material ni esqueleto (esfera de 2 m) que venía en los cinco GLB
    for o in [o for o in bpy.data.objects if o.type == "MESH" and o.name.startswith("Icosphere") and not o.vertex_groups]:
        bpy.data.objects.remove(o, do_unlink=True)

    velocidades = {}
    for clip in CLIPS:
        fbx = os.path.join(dir_mixamo, FUENTE.get(clip, clip) + ".fbx")
        if not os.path.exists(fbx):
            print(f"[aviso] falta {fbx}: se conserva el clip original si existe")
            continue
        nueva, v = retarget(dest, fbx, clip, sc)
        velocidades[clip] = round(v, 3)
        vieja = bpy.data.actions.get(clip)
        if vieja:
            bpy.data.actions.remove(vieja)
        nueva.name = clip

    # Sin pistas NLA del GLB original (apuntaban a las acciones viejas); el exportador toma todas las acciones
    if dest.animation_data:
        for pista in list(dest.animation_data.nla_tracks):
            dest.animation_data.nla_tracks.remove(pista)
        dest.animation_data.action = bpy.data.actions.get("idle")
    for pb in dest.pose.bones:
        pb.location = (0, 0, 0)
        pb.rotation_quaternion = (1, 0, 0, 0)
        pb.scale = (1, 1, 1)

    afinar_cuello_visible(os.path.basename(entrada).split("_")[0])
    pesos_cuerpo_a_polo()
    ajustar_a_polo()
    meter_babero()
    retraer_piel()
    soldar_cuello(dest)

    os.makedirs(os.path.dirname(salida), exist_ok=True)
    opciones = dict(export_format="GLB", use_selection=False, export_yup=True,
                    export_texcoords=True, export_normals=True, export_tangents=False,
                    export_materials="EXPORT", export_image_format="AUTO",
                    export_skins=True, export_influence_nb=4, export_all_influences=False, export_def_bones=True,
                    export_morph=True, export_morph_normal=True, export_morph_tangent=False,
                    export_animations=True, export_animation_mode="ACTIONS", export_force_sampling=True,
                    export_frame_range=False, export_anim_single_armature=True, export_reset_pose_bones=True,
                    export_optimize_animation_size=True, export_apply=False, export_cameras=False, export_lights=False)
    props = bpy.ops.export_scene.gltf.get_rna_type().properties.keys()
    bpy.ops.export_scene.gltf(filepath=salida, **{k: v for k, v in opciones.items() if k in props})

    # Manifiesto: se parte del existente y se actualizan clips, velocidades y procedencia
    man_in = entrada.replace(".glb", "_manifest.json")
    man = json.load(open(man_in, encoding="utf8")) if os.path.exists(man_in) else {}
    man["clips"] = sorted(a.name for a in bpy.data.actions if a.name in CLIPS)
    man["clips_count"] = len(man["clips"])
    man["clip_speed_mps"] = velocidades
    man["animation_source"] = ("Mixamo (Adobe), captura de movimiento: Breathing Idle, Walking, Left Turn, "
                               "Looking Around, Sitting Idle, Running; retarget con tools/avatares_mpfb/retarget_mixamo.py")
    man["notes"] = "Rig de 53 huesos con nombres del motor; clips de captura de movimiento con dedos, columna y pies"
    with open(salida.replace(".glb", "_manifest.json"), "w", encoding="utf8") as f:
        json.dump(man, f, indent=2, ensure_ascii=False)
    print(f"[OK] {salida}")


if __name__ == "__main__":
    main()
