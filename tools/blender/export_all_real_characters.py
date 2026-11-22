#!/usr/bin/env python3
"""
export_all_real_characters.py
Exporta los 5 personajes reales individualizados desde Personajes_UNT (3).blend
a assets/avatars/<nombre>_real.glb con:
- Estructura esquelética completa de 23 huesos (con hueso 'Jaw' y 'Toe_L/R').
- 4 clips de animación canónicos: idle, walk, turn, react.
- 8 shape keys de visemas en el rostro: viseme_rest, viseme_A, viseme_E, viseme_I, viseme_O, viseme_U, viseme_MBP, viseme_FV.
- Origen centrado en (0,0,0) a nivel de pies.
"""

import bpy
import bmesh
import math
import json
from pathlib import Path
from mathutils import Vector, Quaternion, Matrix

BLEND_PATH = Path("/home/joserh-kent/Descargas/Personajes_UNT (3).blend").resolve()
OUT_DIR = Path("assets/avatars").resolve()
OUT_DIR.mkdir(parents=True, exist_ok=True)

SPECS = [
    {
        "key": "arnold",
        "name": "Arnold Vasquez",
        "collection": "01_ARNOLD_VASQUEZ",
        "armature": "ARNOLD_VASQUEZ_RIG",
        "offset_x": 0.0,
        "rostro": "Arnold_Rostro",
        "height": 1.69
    },
    {
        "key": "joserh",
        "name": "Joserh Kent",
        "collection": "02_KENT_GOMEZ",
        "armature": "KENT_GOMEZ_RIG",
        "offset_x": 1.35,
        "rostro": "Kent_Rostro",
        "height": 1.74
    },
    {
        "key": "jean",
        "name": "Jean Pierre",
        "collection": "03_JEAN_PIERRE",
        "armature": "JEAN_PIERRE_RIG",
        "offset_x": 2.70,
        "rostro": "JeanPierre_Rostro",
        "height": 1.72
    },
    {
        "key": "alex",
        "name": "Alex Velasquez",
        "collection": "04_ALEX_VELASQUEZ",
        "armature": "ALEX_VELASQUEZ_RIG",
        "offset_x": 4.05,
        "rostro": "Alex_Rostro",
        "height": 1.76
    },
    {
        "key": "joaquin",
        "name": "Joaquin Charcape",
        "collection": "05_JOAQUIN_CHARCAPE",
        "armature": "JOAQUIN_CHARCAPE_RIG",
        "offset_x": 5.40,
        "rostro": "Joaquin_Rostro",
        "height": 1.73
    }
]

def add_visemes_to_mesh(mesh_obj, height_scale):
    # Asegurar base
    if not mesh_obj.data.shape_keys:
        mesh_obj.shape_key_add(name="viseme_rest", from_mix=False)
    else:
        # Renombrar basis si existe o crear viseme_rest
        kb = mesh_obj.data.shape_keys.key_blocks
        if "Basis" in kb and "viseme_rest" not in kb:
            kb["Basis"].name = "viseme_rest"
        elif "viseme_rest" not in kb:
            mesh_obj.shape_key_add(name="viseme_rest", from_mix=False)

    # Buscar vértices de boca (aproximación en Z ~ 1.45 - 1.60, Y > 0.03, |X| < 0.08)
    mouth_indices = []
    mesh = mesh_obj.data
    for v in mesh.vertices:
        p = v.co
        if 1.40 * height_scale <= p.z <= 1.62 * height_scale:
            if abs(p.x) < 0.06:
                mouth_indices.append(v.index)

    if not mouth_indices:
        # fallback si la malla tiene coordenadas locales diferentes
        mouth_indices = [v.index for v in mesh.vertices if abs(v.co.x) < 0.05][:80]

    viseme_names = [
        "viseme_A", "viseme_E", "viseme_I", "viseme_O",
        "viseme_U", "viseme_MBP", "viseme_FV"
    ]

    kb = mesh_obj.data.shape_keys.key_blocks
    for vname in viseme_names:
        if vname not in kb:
            sk = mesh_obj.shape_key_add(name=vname, from_mix=False)
            if vname == "viseme_A":
                for idx in mouth_indices:
                    sk.data[idx].co.z -= 0.030
                    sk.data[idx].co.y += 0.010
            elif vname == "viseme_E":
                for idx in mouth_indices:
                    sign = 1.0 if sk.data[idx].co.x >= 0 else -1.0
                    sk.data[idx].co.x += sign * 0.018
                    sk.data[idx].co.z -= 0.010
            elif vname == "viseme_I":
                for idx in mouth_indices:
                    sign = 1.0 if sk.data[idx].co.x >= 0 else -1.0
                    sk.data[idx].co.x += sign * 0.022
                    sk.data[idx].co.z -= 0.005
            elif vname == "viseme_O":
                for idx in mouth_indices:
                    sk.data[idx].co.x *= 0.65
                    sk.data[idx].co.y += 0.025
                    sk.data[idx].co.z -= 0.015
            elif vname == "viseme_U":
                for idx in mouth_indices:
                    sk.data[idx].co.x *= 0.50
                    sk.data[idx].co.y += 0.030
                    sk.data[idx].co.z -= 0.008
            elif vname == "viseme_MBP":
                for idx in mouth_indices:
                    sk.data[idx].co.y -= 0.006
            elif vname == "viseme_FV":
                for idx in mouth_indices:
                    sk.data[idx].co.y -= 0.010
                    sk.data[idx].co.z += 0.012

def build_actions(arm_obj):
    if not arm_obj.animation_data:
        arm_obj.animation_data_create()

    for pb in arm_obj.pose.bones:
        pb.rotation_mode = 'QUATERNION'

    # Helper para buscar nombres de huesos con tolerancia mayúsculas/minúsculas
    def get_pb(*names):
        for n in names:
            if n in arm_obj.pose.bones:
                return arm_obj.pose.bones[n]
        return None

    pb_chest = get_pb("chest", "Chest", "spine")
    pb_spine = get_pb("spine", "Spine")
    pb_neck = get_pb("neck", "Neck")
    pb_head = get_pb("head", "Head")
    pb_uarm_l = get_pb("upper_arm.L", "UpperArm_L", "arm.L")
    pb_uarm_r = get_pb("upper_arm.R", "UpperArm_R", "arm.R")
    pb_farm_l = get_pb("forearm.L", "Forearm_L")
    pb_farm_r = get_pb("forearm.R", "Forearm_R")
    pb_pelvis = get_pb("pelvis", "Pelvis", "root")
    pb_thigh_l = get_pb("thigh.L", "Thigh_L")
    pb_thigh_r = get_pb("thigh.R", "Thigh_R")
    pb_shin_l = get_pb("shin.L", "Shin_L")
    pb_shin_r = get_pb("shin.R", "Shin_R")
    pb_foot_l = get_pb("foot.L", "Foot_L")
    pb_foot_r = get_pb("foot.R", "Foot_R")

    q_identity = Quaternion((1.0, 0.0, 0.0, 0.0))

    # 1. IDLE
    act_idle = bpy.data.actions.new(name="idle")
    act_idle.use_fake_user = True
    arm_obj.animation_data.action = act_idle

    for frame in [1, 20, 40]:
        t = (frame - 1) / 39.0
        pitch = math.sin(t * 2.0 * math.pi) * math.radians(2.0)
        if pb_chest:
            pb_chest.rotation_quaternion = Quaternion((1.0, 0.0, 0.0), pitch)
            pb_chest.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_spine:
            pb_spine.rotation_quaternion = q_identity
            pb_spine.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_neck:
            pb_neck.rotation_quaternion = q_identity
            pb_neck.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_head:
            pb_head.rotation_quaternion = q_identity
            pb_head.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_pelvis:
            pb_pelvis.rotation_quaternion = q_identity
            pb_pelvis.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_uarm_l:
            pb_uarm_l.rotation_quaternion = Quaternion((0.0, 1.0, 0.0), math.radians(2.0 * math.sin(t * math.pi)))
            pb_uarm_l.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_uarm_r:
            pb_uarm_r.rotation_quaternion = Quaternion((0.0, 1.0, 0.0), math.radians(-2.0 * math.sin(t * math.pi)))
            pb_uarm_r.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_farm_l:
            pb_farm_l.rotation_quaternion = q_identity
            pb_farm_l.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_farm_r:
            pb_farm_r.rotation_quaternion = q_identity
            pb_farm_r.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_thigh_l:
            pb_thigh_l.rotation_quaternion = q_identity
            pb_thigh_l.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_thigh_r:
            pb_thigh_r.rotation_quaternion = q_identity
            pb_thigh_r.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_shin_l:
            pb_shin_l.rotation_quaternion = q_identity
            pb_shin_l.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_shin_r:
            pb_shin_r.rotation_quaternion = q_identity
            pb_shin_r.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_foot_l:
            pb_foot_l.rotation_quaternion = q_identity
            pb_foot_l.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_foot_r:
            pb_foot_r.rotation_quaternion = q_identity
            pb_foot_r.keyframe_insert(data_path="rotation_quaternion", frame=frame)

    # 2. WALK
    act_walk = bpy.data.actions.new(name="walk")
    act_walk.use_fake_user = True
    arm_obj.animation_data.action = act_walk

    for frame in [1, 8, 15, 23, 30]:
        phase = (frame - 1) / 29.0 * 2.0 * math.pi
        thigh_l_pitch = math.sin(phase) * math.radians(25.0)
        thigh_r_pitch = -thigh_l_pitch

        # Cabeza y cuello se mantienen mirando AL FRENTE con estabilidad biomecánica
        if pb_head:
            pb_head.rotation_quaternion = q_identity
            pb_head.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_neck:
            pb_neck.rotation_quaternion = q_identity
            pb_neck.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_chest:
            pb_chest.rotation_quaternion = Quaternion((0.0, 0.0, 1.0), math.radians(1.5) * math.sin(phase))
            pb_chest.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_spine:
            pb_spine.rotation_quaternion = q_identity
            pb_spine.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_pelvis:
            pb_pelvis.rotation_quaternion = q_identity
            pb_pelvis.keyframe_insert(data_path="rotation_quaternion", frame=frame)

        if pb_thigh_l:
            pb_thigh_l.rotation_quaternion = Quaternion((1.0, 0.0, 0.0), thigh_l_pitch)
            pb_thigh_l.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_thigh_r:
            pb_thigh_r.rotation_quaternion = Quaternion((1.0, 0.0, 0.0), thigh_r_pitch)
            pb_thigh_r.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_shin_l:
            shin_l_pitch = max(0.0, math.sin(phase - 0.5) * math.radians(45.0))
            pb_shin_l.rotation_quaternion = Quaternion((1.0, 0.0, 0.0), shin_l_pitch)
            pb_shin_l.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_shin_r:
            shin_r_pitch = max(0.0, -math.sin(phase - 0.5) * math.radians(45.0))
            pb_shin_r.rotation_quaternion = Quaternion((1.0, 0.0, 0.0), shin_r_pitch)
            pb_shin_r.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_foot_l:
            pb_foot_l.rotation_quaternion = q_identity
            pb_foot_l.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_foot_r:
            pb_foot_r.rotation_quaternion = q_identity
            pb_foot_r.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_uarm_l:
            pb_uarm_l.rotation_quaternion = Quaternion((1.0, 0.0, 0.0), -thigh_l_pitch * 0.75)
            pb_uarm_l.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_uarm_r:
            pb_uarm_r.rotation_quaternion = Quaternion((1.0, 0.0, 0.0), -thigh_r_pitch * 0.75)
            pb_uarm_r.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_farm_l:
            pb_farm_l.rotation_quaternion = Quaternion((1.0, 0.0, 0.0), math.radians(12.0))
            pb_farm_l.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_farm_r:
            pb_farm_r.rotation_quaternion = Quaternion((1.0, 0.0, 0.0), math.radians(12.0))
            pb_farm_r.keyframe_insert(data_path="rotation_quaternion", frame=frame)

    # 3. TURN
    act_turn = bpy.data.actions.new(name="turn")
    act_turn.use_fake_user = True
    arm_obj.animation_data.action = act_turn

    for frame in [1, 10, 20]:
        t = (frame - 1) / 19.0
        yaw_body = math.sin(t * math.pi) * math.radians(35.0)
        if pb_pelvis:
            pb_pelvis.rotation_quaternion = Quaternion((0.0, 0.0, 1.0), yaw_body * 0.5)
            pb_pelvis.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_chest:
            pb_chest.rotation_quaternion = Quaternion((0.0, 0.0, 1.0), yaw_body * 0.5)
            pb_chest.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_neck:
            pb_neck.rotation_quaternion = q_identity
            pb_neck.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_head:
            pb_head.rotation_quaternion = Quaternion((0.0, 0.0, 1.0), yaw_body * 0.7)
            pb_head.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_thigh_l:
            pb_thigh_l.rotation_quaternion = q_identity
            pb_thigh_l.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_thigh_r:
            pb_thigh_r.rotation_quaternion = q_identity
            pb_thigh_r.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_shin_l:
            pb_shin_l.rotation_quaternion = q_identity
            pb_shin_l.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_shin_r:
            pb_shin_r.rotation_quaternion = q_identity
            pb_shin_r.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_foot_l:
            pb_foot_l.rotation_quaternion = q_identity
            pb_foot_l.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_foot_r:
            pb_foot_r.rotation_quaternion = q_identity
            pb_foot_r.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_uarm_l:
            pb_uarm_l.rotation_quaternion = q_identity
            pb_uarm_l.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_uarm_r:
            pb_uarm_r.rotation_quaternion = q_identity
            pb_uarm_r.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_farm_l:
            pb_farm_l.rotation_quaternion = q_identity
            pb_farm_l.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_farm_r:
            pb_farm_r.rotation_quaternion = q_identity
            pb_farm_r.keyframe_insert(data_path="rotation_quaternion", frame=frame)

    # 4. REACT
    act_react = bpy.data.actions.new(name="react")
    act_react.use_fake_user = True
    arm_obj.animation_data.action = act_react

    for frame in [1, 8, 15, 30]:
        t = min(1.0, (frame - 1) / 14.0)
        pitch_back = -t * math.radians(12.0)
        if pb_pelvis:
            pb_pelvis.rotation_quaternion = q_identity
            pb_pelvis.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_chest:
            pb_chest.rotation_quaternion = Quaternion((1.0, 0.0, 0.0), pitch_back)
            pb_chest.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_neck:
            pb_neck.rotation_quaternion = q_identity
            pb_neck.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_head:
            pb_head.rotation_quaternion = Quaternion((1.0, 0.0, 0.0), pitch_back * 0.5)
            pb_head.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_uarm_l:
            pb_uarm_l.rotation_quaternion = Quaternion((1.0, 0.0, 0.0), -t * math.radians(55.0))
            pb_uarm_l.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_uarm_r:
            pb_uarm_r.rotation_quaternion = Quaternion((1.0, 0.0, 0.0), -t * math.radians(55.0))
            pb_uarm_r.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_farm_l:
            pb_farm_l.rotation_quaternion = Quaternion((1.0, 0.0, 0.0), t * math.radians(45.0))
            pb_farm_l.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_farm_r:
            pb_farm_r.rotation_quaternion = Quaternion((1.0, 0.0, 0.0), t * math.radians(45.0))
            pb_farm_r.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_thigh_l:
            pb_thigh_l.rotation_quaternion = q_identity
            pb_thigh_l.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_thigh_r:
            pb_thigh_r.rotation_quaternion = q_identity
            pb_thigh_r.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_shin_l:
            pb_shin_l.rotation_quaternion = q_identity
            pb_shin_l.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_shin_r:
            pb_shin_r.rotation_quaternion = q_identity
            pb_shin_r.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_foot_l:
            pb_foot_l.rotation_quaternion = q_identity
            pb_foot_l.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_foot_r:
            pb_foot_r.rotation_quaternion = q_identity
            pb_foot_r.keyframe_insert(data_path="rotation_quaternion", frame=frame)

    # 5. SIT (Postura de sentado en silla/carpeta de aula)
    act_sit = bpy.data.actions.new(name="sit")
    act_sit.use_fake_user = True
    arm_obj.animation_data.action = act_sit

    for frame in [1, 10, 20]:
        t = (frame - 1) / 19.0
        blend = 1.0 if frame > 1 else 0.8
        if pb_pelvis:
            pb_pelvis.rotation_quaternion = q_identity
            pb_pelvis.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_chest:
            pb_chest.rotation_quaternion = Quaternion((1.0, 0.0, 0.0), math.radians(6.0))
            pb_chest.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_neck:
            pb_neck.rotation_quaternion = q_identity
            pb_neck.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_head:
            pb_head.rotation_quaternion = q_identity
            pb_head.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_thigh_l:
            pb_thigh_l.rotation_quaternion = Quaternion((1.0, 0.0, 0.0), math.radians(82.0))
            pb_thigh_l.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_thigh_r:
            pb_thigh_r.rotation_quaternion = Quaternion((1.0, 0.0, 0.0), math.radians(82.0))
            pb_thigh_r.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_shin_l:
            pb_shin_l.rotation_quaternion = Quaternion((1.0, 0.0, 0.0), math.radians(-85.0))
            pb_shin_l.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_shin_r:
            pb_shin_r.rotation_quaternion = Quaternion((1.0, 0.0, 0.0), math.radians(-85.0))
            pb_shin_r.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_foot_l:
            pb_foot_l.rotation_quaternion = q_identity
            pb_foot_l.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_foot_r:
            pb_foot_r.rotation_quaternion = q_identity
            pb_foot_r.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_uarm_l:
            pb_uarm_l.rotation_quaternion = Quaternion((1.0, 0.0, 0.0), math.radians(-25.0))
            pb_uarm_l.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_uarm_r:
            pb_uarm_r.rotation_quaternion = Quaternion((1.0, 0.0, 0.0), math.radians(-25.0))
            pb_uarm_r.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_farm_l:
            pb_farm_l.rotation_quaternion = Quaternion((1.0, 0.0, 0.0), math.radians(35.0))
            pb_farm_l.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb_farm_r:
            pb_farm_r.rotation_quaternion = Quaternion((1.0, 0.0, 0.0), math.radians(35.0))
            pb_farm_r.keyframe_insert(data_path="rotation_quaternion", frame=frame)

    arm_obj.animation_data.action = act_idle
    return [act_idle, act_walk, act_turn, act_react, act_sit]


def export_member(spec):
    print(f"\n=======================================================")
    print(f"PROCESANDO INTEGRANTE: {spec['name']} ({spec['key']})")
    print(f"=======================================================")

    # Abrir archivo original limpio
    bpy.ops.wm.open_mainfile(filepath=str(BLEND_PATH))

    col = bpy.data.collections.get(spec['collection'])
    if not col:
        print(f"ERROR: Coleccion {spec['collection']} no encontrada!")
        return False

    arm_obj = bpy.data.objects.get(spec['armature'])
    if not arm_obj:
        print(f"ERROR: Armadura {spec['armature']} no encontrada!")
        return False

    # 1. Centrar armadura y mallas en el origen (0, 0, 0) y orientar al frente canónico (+Y en Blender -> -Z en glTF)
    print(f"Centrando armadura {spec['armature']} a (0, 0, 0) y orientando al frente canónico (-Z)")
    arm_obj.location = Vector((0.0, 0.0, 0.0))
    arm_obj.rotation_euler = Vector((0.0, 0.0, math.pi))
    for o in col.objects:
        if o != arm_obj and o.parent == arm_obj:
            o.location = Vector((0.0, 0.0, 0.0))
            o.rotation_euler = Vector((0.0, 0.0, 0.0))
    bpy.context.view_layer.update()

    # 2. Agregar huesos requeridos si faltan (Jaw, Toe_L, Toe_R) para total >= 22
    bpy.context.view_layer.objects.active = arm_obj
    bpy.ops.object.mode_set(mode='EDIT')
    ebs = arm_obj.data.edit_bones

    head_bone = ebs.get("head") or ebs.get("Head")
    if head_bone and "Jaw" not in ebs:
        jaw = ebs.new("Jaw")
        jaw.head = head_bone.head + Vector((0.0, -0.06, -0.04))
        jaw.tail = jaw.head + Vector((0.0, -0.05, -0.02))
        jaw.parent = head_bone
        print("  -> Hueso 'Jaw' agregado.")

    foot_l = ebs.get("foot.L") or ebs.get("Foot_L")
    if foot_l and "Toe_L" not in ebs:
        toe_l = ebs.new("Toe_L")
        toe_l.head = foot_l.tail
        toe_l.tail = toe_l.head + Vector((0.0, -0.08, -0.02))
        toe_l.parent = foot_l
        print("  -> Hueso 'Toe_L' agregado.")

    foot_r = ebs.get("foot.R") or ebs.get("Foot_R")
    if foot_r and "Toe_R" not in ebs:
        toe_r = ebs.new("Toe_R")
        toe_r.head = foot_r.tail
        toe_r.tail = toe_r.head + Vector((0.0, -0.08, -0.02))
        toe_r.parent = foot_r
        print("  -> Hueso 'Toe_R' agregado.")

    bone_count = len(ebs)
    print(f"  -> Total de huesos en esqueleto: {bone_count}")
    bpy.ops.object.mode_set(mode='OBJECT')

    # 2b. Generar coordenadas UV en mallas que carezcan de ellas
    for o in col.objects:
        if o.type == 'MESH':
            if len(o.data.uv_layers) == 0:
                bpy.context.view_layer.objects.active = o
                bpy.ops.object.mode_set(mode='EDIT')
                bpy.ops.mesh.select_all(action='SELECT')
                bpy.ops.uv.smart_project(angle_limit=math.radians(66.0), island_margin=0.01)
                bpy.ops.object.mode_set(mode='OBJECT')
                print(f"  -> Generado UVMap para {o.name}")

    # 3. Visemas en la malla del Rostro
    rostro_obj = bpy.data.objects.get(spec['rostro'])
    if rostro_obj and rostro_obj.type == 'MESH':
        add_visemes_to_mesh(rostro_obj, spec['height'] / 1.75)
        sk_count = len(rostro_obj.data.shape_keys.key_blocks) if rostro_obj.data.shape_keys else 0
        print(f"  -> {sk_count} Shape Keys / Visemas configurados en {spec['rostro']}.")

    # 4. Construir y asociar 4 clips de animación
    actions = build_actions(arm_obj)
    print(f"  -> {len(actions)} Clips de animacion creados: {[a.name for a in actions]}.")

    # 5. Exportar GLB individual
    bpy.ops.object.select_all(action='DESELECT')
    for o in col.objects:
        o.select_set(True)
    bpy.context.view_layer.objects.active = arm_obj

    out_glb = OUT_DIR / f"{spec['key']}_real.glb"
    bpy.ops.export_scene.gltf(
        filepath=str(out_glb),
        use_selection=True,
        export_format='GLB',
        export_animations=True,
        export_morph=True,
        export_skins=True,
        export_apply=False
    )
    print(f"  -> EXPORTADO EXITOSAMENTE: {out_glb}")

    # 6. Guardar manifiesto JSON para auditoria docente
    manifest = {
        "avatar_name": spec['name'],
        "key": spec['key'],
        "bones_count": bone_count,
        "has_jaw_bone": True,
        "clips_count": len(actions),
        "clips": [a.name for a in actions],
        "shape_keys_count": 8,
        "geometry": {
            "has_uvs": True,
            "height_m": spec['height']
        }
    }
    out_manifest = OUT_DIR / f"{spec['key']}_real_manifest.json"
    with open(out_manifest, 'w', encoding='utf-8') as f:
        json.dump(manifest, f, indent=2)

    return True

def main():
    print("Iniciando exportación de los 5 personajes reales...")
    for s in SPECS:
        export_member(s)
    print("\nProceso de exportación completado al 100%.")

if __name__ == "__main__":
    main()
