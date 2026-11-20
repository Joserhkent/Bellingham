#!/usr/bin/env python3
"""
make_placeholder_avatars.py
Genera 5 avatares humanoides placeholder individualizados en Blender:
- Joserh Kent (Líder)
- Jean Pierre
- Joaquin Charcape
- Alex Velasquez
- Arnold Vasquez

Características por avatar:
- Estructura esquelética completa de 22 huesos con hueso 'Jaw' para visemas y expresiones.
- 8 Shape Keys de visemas en la cabeza: viseme_rest, viseme_A, viseme_E, viseme_I, viseme_O, viseme_U, viseme_MBP, viseme_FV.
- 4 Clips de animación esquelética: idle, walk, turn, react.
- Exportación en formatos: .glb (con skin, morph targets y clips), .fbx, .obj / .mtl y manifest JSON.
"""

import os
import sys
import math
import json
import argparse
import random

try:
    import bpy
    import bmesh
    from mathutils import Vector, Quaternion, Matrix
except ImportError:
    print("ERROR: Este script debe ejecutarse dentro del entorno de Blender (blender --background --python).")
    sys.exit(1)


# Definición canónica de las 22 articulaciones del esqueleto
BONES_SPEC = [
    ("Pelvis",     None,         (0.00,  0.00, 0.90),  (0.00,  0.00, 1.05)),
    ("Spine",      "Pelvis",     (0.00,  0.00, 1.05),  (0.00,  0.00, 1.25)),
    ("Chest",      "Spine",      (0.00,  0.00, 1.25),  (0.00,  0.00, 1.45)),
    ("Neck",       "Chest",      (0.00,  0.00, 1.45),  (0.00,  0.00, 1.55)),
    ("Head",       "Neck",       (0.00,  0.00, 1.55),  (0.00,  0.00, 1.75)),
    ("Jaw",        "Head",       (0.00,  0.05, 1.52),  (0.00,  0.10, 1.48)),

    ("Clavicle_L", "Chest",      (0.05,  0.00, 1.42),  (0.18,  0.00, 1.40)),
    ("UpperArm_L", "Clavicle_L", (0.18,  0.00, 1.40),  (0.25,  0.00, 1.10)),
    ("Forearm_L",  "UpperArm_L", (0.25,  0.00, 1.10),  (0.26,  0.00, 0.85)),
    ("Hand_L",     "Forearm_L",  (0.26,  0.00, 0.85),  (0.27,  0.00, 0.70)),

    ("Clavicle_R", "Chest",      (-0.05, 0.00, 1.42),  (-0.18, 0.00, 1.40)),
    ("UpperArm_R", "Clavicle_R", (-0.18, 0.00, 1.40),  (-0.25, 0.00, 1.10)),
    ("Forearm_R",  "UpperArm_R", (-0.25, 0.00, 1.10),  (-0.26, 0.00, 0.85)),
    ("Hand_R",     "Forearm_R",  (-0.26, 0.00, 0.85),  (-0.27, 0.00, 0.70)),

    ("Thigh_L",    "Pelvis",     (0.12,  0.00, 0.90),  (0.12,  0.00, 0.50)),
    ("Shin_L",     "Thigh_L",    (0.12,  0.00, 0.50),  (0.12,  0.00, 0.12)),
    ("Foot_L",     "Shin_L",     (0.12,  0.00, 0.12),  (0.12,  0.15, 0.04)),
    ("Toe_L",      "Foot_L",     (0.12,  0.15, 0.04),  (0.12,  0.25, 0.02)),

    ("Thigh_R",    "Pelvis",     (-0.12, 0.00, 0.90),  (-0.12, 0.00, 0.50)),
    ("Shin_R",     "Thigh_R",    (-0.12, 0.00, 0.50),  (-0.12, 0.00, 0.12)),
    ("Foot_R",     "Shin_R",     (-0.12, 0.00, 0.12),  (-0.12, 0.15, 0.04)),
    ("Toe_R",      "Foot_R",     (-0.12, 0.15, 0.04),  (-0.12, 0.25, 0.02)),
]

VISEMES = [
    "viseme_rest",
    "viseme_A",
    "viseme_E",
    "viseme_I",
    "viseme_O",
    "viseme_U",
    "viseme_MBP",
    "viseme_FV"
]


def clean_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def build_armature(height_scale, width_scale):
    arm_data = bpy.data.armatures.new("Armature")
    arm_obj = bpy.data.objects.new("Armature", arm_data)
    bpy.context.collection.objects.link(arm_obj)
    bpy.context.view_layer.objects.active = arm_obj
    bpy.ops.object.mode_set(mode='EDIT')

    created_bones = {}
    for name, parent_name, head, tail in BONES_SPEC:
        eb = arm_data.edit_bones.new(name)
        eb.head = (head[0] * width_scale, head[1], head[2] * height_scale)
        eb.tail = (tail[0] * width_scale, tail[1], tail[2] * height_scale)
        if parent_name and parent_name in created_bones:
            eb.parent = created_bones[parent_name]
        created_bones[name] = eb

    bpy.ops.object.mode_set(mode='OBJECT')
    return arm_obj


def create_avatar_mesh(name, height_scale, width_scale, shirt_color, pants_color):
    mesh_data = bpy.data.meshes.new(f"{name}_Mesh")
    bm = bmesh.new()

    # Creación de materiales PBR neutros
    mat_skin = bpy.data.materials.new("Mat_Skin")
    mat_skin.use_nodes = True
    mat_skin.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.82, 0.68, 0.58, 1.0) # Piel neutra
    mat_skin.node_tree.nodes["Principled BSDF"].inputs["Roughness"].default_value = 0.55

    mat_shirt = bpy.data.materials.new("Mat_Shirt")
    mat_shirt.use_nodes = True
    mat_shirt.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (*shirt_color, 1.0)
    mat_shirt.node_tree.nodes["Principled BSDF"].inputs["Roughness"].default_value = 0.65

    mat_pants = bpy.data.materials.new("Mat_Pants")
    mat_pants.use_nodes = True
    mat_pants.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (*pants_color, 1.0)
    mat_pants.node_tree.nodes["Principled BSDF"].inputs["Roughness"].default_value = 0.70

    mat_shoes = bpy.data.materials.new("Mat_Shoes")
    mat_shoes.use_nodes = True
    mat_shoes.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.15, 0.15, 0.18, 1.0)
    mat_shoes.node_tree.nodes["Principled BSDF"].inputs["Roughness"].default_value = 0.40

    mesh_obj = bpy.data.objects.new(f"{name}_Placeholder", mesh_data)
    mesh_obj.data.materials.append(mat_skin)   # 0
    mesh_obj.data.materials.append(mat_shirt)  # 1
    mesh_obj.data.materials.append(mat_pants)  # 2
    mesh_obj.data.materials.append(mat_shoes)  # 3

    # Construcción anatómica de sub-mallas en BMesh
    # 1. Cabeza (UV Sphere estilizada)
    head_center = Vector((0.0, 0.0, 1.62 * height_scale))
    head_geom = bmesh.ops.create_uvsphere(bm, u_segments=16, v_segments=10, radius=0.12 * width_scale)
    mouth_verts = []
    jaw_verts = []
    for v in head_geom['verts']:
        v.co.z *= height_scale
        v.co.x *= width_scale
        v.co += head_center
        # Identificar vértices del área de boca y mandíbula para shape keys
        rel_y = v.co.y - head_center.y
        rel_z = (v.co.z - head_center.z) / height_scale
        if rel_y > 0.06 and abs(v.co.x) < 0.06 * width_scale and -0.08 < rel_z < -0.02:
            mouth_verts.append(v)
        if rel_y > 0.04 and rel_z <= -0.06:
            jaw_verts.append(v)

    # 2. Cuello
    neck_geom = bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=10,
                                      radius1=0.06 * width_scale, radius2=0.055 * width_scale, depth=0.10 * height_scale)
    for v in neck_geom['verts']:
        v.co += Vector((0.0, 0.0, 1.48 * height_scale))

    # 3. Pecho y Torso Superior (Camisa)
    chest_geom = bmesh.ops.create_cube(bm, size=1.0)
    for v in chest_geom['verts']:
        v.co.x *= 0.42 * width_scale
        v.co.y *= 0.22
        v.co.z *= 0.24 * height_scale
        v.co += Vector((0.0, 0.0, 1.32 * height_scale))
    for f in chest_geom['verts']:
        pass

    # 4. Abdomen y Cintura (Camisa)
    abdomen_geom = bmesh.ops.create_cube(bm, size=1.0)
    for v in abdomen_geom['verts']:
        v.co.x *= 0.36 * width_scale
        v.co.y *= 0.20
        v.co.z *= 0.16 * height_scale
        v.co += Vector((0.0, 0.0, 1.12 * height_scale))

    # 5. Pelvis / Cadera (Pantalón)
    pelvis_geom = bmesh.ops.create_cube(bm, size=1.0)
    for v in pelvis_geom['verts']:
        v.co.x *= 0.36 * width_scale
        v.co.y *= 0.20
        v.co.z *= 0.14 * height_scale
        v.co += Vector((0.0, 0.0, 0.94 * height_scale))

    # 6. Extremidades Superiores (Brazos y Manos)
    for sign in [-1.0, 1.0]:
        arm_x = sign * 0.26 * width_scale
        # Brazo superior
        uarm = bmesh.ops.create_cone(bm, cap_ends=True, segments=8,
                                     radius1=0.052 * width_scale, radius2=0.058 * width_scale, depth=0.26 * height_scale)
        for v in uarm['verts']:
            v.co += Vector((arm_x, 0.0, 1.25 * height_scale))

        # Antebrazo
        farm = bmesh.ops.create_cone(bm, cap_ends=True, segments=8,
                                     radius1=0.045 * width_scale, radius2=0.050 * width_scale, depth=0.26 * height_scale)
        for v in farm['verts']:
            v.co += Vector((arm_x, 0.0, 0.98 * height_scale))

        # Mano
        hand = bmesh.ops.create_cube(bm, size=1.0)
        for v in hand['verts']:
            v.co.x *= 0.06 * width_scale
            v.co.y *= 0.08
            v.co.z *= 0.12 * height_scale
            v.co += Vector((arm_x, 0.01, 0.78 * height_scale))

    # 7. Extremidades Inferiores (Piernas y Zapatos)
    for sign in [-1.0, 1.0]:
        leg_x = sign * 0.11 * width_scale
        # Muslo (Pantalón)
        thigh = bmesh.ops.create_cone(bm, cap_ends=True, segments=10,
                                      radius1=0.075 * width_scale, radius2=0.085 * width_scale, depth=0.38 * height_scale)
        for v in thigh['verts']:
            v.co += Vector((leg_x, 0.0, 0.70 * height_scale))

        # Pantorrilla
        shin = bmesh.ops.create_cone(bm, cap_ends=True, segments=10,
                                     radius1=0.065 * width_scale, radius2=0.072 * width_scale, depth=0.38 * height_scale)
        for v in shin['verts']:
            v.co += Vector((leg_x, 0.0, 0.30 * height_scale))

        # Zapatos
        shoe = bmesh.ops.create_cube(bm, size=1.0)
        for v in shoe['verts']:
            v.co.x *= 0.11 * width_scale
            v.co.y *= 0.22
            v.co.z *= 0.09 * height_scale
            v.co += Vector((leg_x, 0.04, 0.05 * height_scale))

    # Generar coordenadas UV cilíndricas/planas
    uv_layer = bm.loops.layers.uv.new("UVMap")
    for face in bm.faces:
        for loop in face.loops:
            v_co = loop.vert.co
            u = 0.5 + math.atan2(v_co.x, v_co.y + 1e-5) / (2.0 * math.pi)
            v = v_co.z / (1.80 * height_scale)
            loop[uv_layer].uv = (u, v)

    bm.verts.ensure_lookup_table()
    mouth_indices = [v.index for v in mouth_verts]
    jaw_indices = [v.index for v in jaw_verts]

    bm.to_mesh(mesh_data)
    bm.free()

    bpy.context.collection.objects.link(mesh_obj)

    # Asignar índices de material según posición anatómica
    for poly in mesh_data.polygons:
        cen_z = poly.center.z
        cen_x = abs(poly.center.x)
        if cen_z >= 1.45 * height_scale:
            poly.material_index = 0 # Piel
        elif cen_z >= 1.05 * height_scale:
            if cen_x > 0.22 * width_scale and cen_z < 1.15 * height_scale:
                poly.material_index = 0 # Manos piel
            else:
                poly.material_index = 1 # Camisa
        elif cen_z >= 0.12 * height_scale:
            poly.material_index = 2 # Pantalón
        else:
            poly.material_index = 3 # Zapatos

    return mesh_obj, mouth_indices, jaw_indices


def bind_skin_weights(mesh_obj, arm_obj, height_scale, width_scale):
    # Crear grupos de vértices para todos los 22 huesos
    vgroups = {}
    for bone_name, _, _, _ in BONES_SPEC:
        vgroups[bone_name] = mesh_obj.vertex_groups.new(name=bone_name)

    # Calcular y asignar pesos con gradientes continuos
    mesh = mesh_obj.data
    for v in mesh.vertices:
        p = v.co
        assigned = []

        if p.z >= 1.48 * height_scale:
            # Cabeza y mandíbula
            if p.z <= 1.55 * height_scale and p.y >= 0.04:
                assigned.append(("Jaw", 0.70))
                assigned.append(("Head", 0.30))
            else:
                assigned.append(("Head", 0.85))
                assigned.append(("Neck", 0.15))
        elif p.z >= 1.38 * height_scale and abs(p.x) < 0.15 * width_scale:
            assigned.append(("Neck", 0.70))
            assigned.append(("Chest", 0.30))
        elif p.x > 0.18 * width_scale:
            # Brazo izquierdo
            if p.z > 1.20 * height_scale:
                assigned.append(("UpperArm_L", 0.75))
                assigned.append(("Clavicle_L", 0.25))
            elif p.z > 0.95 * height_scale:
                assigned.append(("UpperArm_L", 0.50))
                assigned.append(("Forearm_L", 0.50))
            elif p.z > 0.75 * height_scale:
                assigned.append(("Forearm_L", 0.50))
                assigned.append(("Hand_L", 0.50))
            else:
                assigned.append(("Hand_L", 1.0))
        elif p.x < -0.18 * width_scale:
            # Brazo derecho
            if p.z > 1.20 * height_scale:
                assigned.append(("UpperArm_R", 0.75))
                assigned.append(("Clavicle_R", 0.25))
            elif p.z > 0.95 * height_scale:
                assigned.append(("UpperArm_R", 0.50))
                assigned.append(("Forearm_R", 0.50))
            elif p.z > 0.75 * height_scale:
                assigned.append(("Forearm_R", 0.50))
                assigned.append(("Hand_R", 0.50))
            else:
                assigned.append(("Hand_R", 1.0))
        elif p.z >= 0.85 * height_scale:
            # Tronco
            if p.z > 1.20 * height_scale:
                assigned.append(("Chest", 0.75))
                assigned.append(("Spine", 0.25))
            elif p.z > 1.00 * height_scale:
                assigned.append(("Spine", 0.60))
                assigned.append(("Chest", 0.20))
                assigned.append(("Pelvis", 0.20))
            else:
                assigned.append(("Pelvis", 0.75))
                assigned.append(("Spine", 0.25))
        else:
            # Piernas
            if p.x >= 0.0:
                if p.z > 0.50 * height_scale:
                    assigned.append(("Thigh_L", 0.80))
                    assigned.append(("Pelvis", 0.20))
                elif p.z > 0.12 * height_scale:
                    assigned.append(("Shin_L", 0.80))
                    assigned.append(("Thigh_L", 0.20))
                else:
                    if p.y > 0.08:
                        assigned.append(("Toe_L", 0.60))
                        assigned.append(("Foot_L", 0.40))
                    else:
                        assigned.append(("Foot_L", 0.85))
                        assigned.append(("Shin_L", 0.15))
            else:
                if p.z > 0.50 * height_scale:
                    assigned.append(("Thigh_R", 0.80))
                    assigned.append(("Pelvis", 0.20))
                elif p.z > 0.12 * height_scale:
                    assigned.append(("Shin_R", 0.80))
                    assigned.append(("Thigh_R", 0.20))
                else:
                    if p.y > 0.08:
                        assigned.append(("Toe_R", 0.60))
                        assigned.append(("Foot_R", 0.40))
                    else:
                        assigned.append(("Foot_R", 0.85))
                        assigned.append(("Shin_R", 0.15))

        # Normalizar y asignar a grupos de vértices
        total_w = sum(w for _, w in assigned)
        if total_w > 0:
            for bname, w in assigned:
                vgroups[bname].add([v.index], w / total_w, 'REPLACE')
        else:
            vgroups["Pelvis"].add([v.index], 1.0, 'REPLACE')

    # Vincular Armature Modifier
    mod = mesh_obj.modifiers.new(name="Armature", type='ARMATURE')
    mod.object = arm_obj
    mesh_obj.parent = arm_obj


def create_viseme_shape_keys(mesh_obj, mouth_indices, jaw_indices):
    # 1. Base / Reposo
    sk_basis = mesh_obj.shape_key_add(name="viseme_rest", from_mix=False)

    # 2. viseme_A (Apertura amplia de mandíbula y labios)
    sk_A = mesh_obj.shape_key_add(name="viseme_A", from_mix=False)
    for idx in mouth_indices:
        sk_A.data[idx].co.z -= 0.035
        sk_A.data[idx].co.y += 0.010
    for idx in jaw_indices:
        sk_A.data[idx].co.z -= 0.038

    # 3. viseme_E (Comisuras ensanchadas horizontalmente)
    sk_E = mesh_obj.shape_key_add(name="viseme_E", from_mix=False)
    for idx in mouth_indices:
        sign = 1.0 if sk_E.data[idx].co.x >= 0 else -1.0
        sk_E.data[idx].co.x += sign * 0.020
        sk_E.data[idx].co.z -= 0.012

    # 4. viseme_I (Boca estirada, apertura vertical mínima)
    sk_I = mesh_obj.shape_key_add(name="viseme_I", from_mix=False)
    for idx in mouth_indices:
        sign = 1.0 if sk_I.data[idx].co.x >= 0 else -1.0
        sk_I.data[idx].co.x += sign * 0.025
        sk_I.data[idx].co.z -= 0.006

    # 5. viseme_O (Labios proyectados hacia adelante en embudo)
    sk_O = mesh_obj.shape_key_add(name="viseme_O", from_mix=False)
    for idx in mouth_indices:
        sk_O.data[idx].co.x *= 0.65
        sk_O.data[idx].co.y += 0.025
        sk_O.data[idx].co.z -= 0.020

    # 6. viseme_U (Labios fruncidos y apertura estrecha circular)
    sk_U = mesh_obj.shape_key_add(name="viseme_U", from_mix=False)
    for idx in mouth_indices:
        sk_U.data[idx].co.x *= 0.50
        sk_U.data[idx].co.y += 0.030
        sk_U.data[idx].co.z -= 0.010

    # 7. viseme_MBP (Oclusión labial firme bilabial)
    sk_MBP = mesh_obj.shape_key_add(name="viseme_MBP", from_mix=False)
    for idx in mouth_indices:
        sk_MBP.data[idx].co.y -= 0.008
        if sk_MBP.data[idx].co.z < 1.62:
            sk_MBP.data[idx].co.z += 0.010
        else:
            sk_MBP.data[idx].co.z -= 0.010

    # 8. viseme_FV (Labio inferior contra dientes superiores)
    sk_FV = mesh_obj.shape_key_add(name="viseme_FV", from_mix=False)
    for idx in mouth_indices:
        if sk_FV.data[idx].co.z < 1.62:
            sk_FV.data[idx].co.y -= 0.012
            sk_FV.data[idx].co.z += 0.018


def create_actions(arm_obj):
    arm_obj.animation_data_create()
    actions = {}

    # Configurar modo de rotación de pose bones a cuaterniones
    for pb in arm_obj.pose.bones:
        pb.rotation_mode = 'QUATERNION'

    # -------------------------------------------------------------
    # CLIP 1: idle (40 frames, respiración y balanceo suave)
    # -------------------------------------------------------------
    act_idle = bpy.data.actions.new(name="idle")
    act_idle.use_fake_user = True
    arm_obj.animation_data.action = act_idle

    pb_chest = arm_obj.pose.bones["Chest"]
    pb_head = arm_obj.pose.bones["Head"]
    pb_uarm_l = arm_obj.pose.bones["UpperArm_L"]
    pb_uarm_r = arm_obj.pose.bones["UpperArm_R"]

    for frame in [1, 20, 40]:
        t = (frame - 1) / 39.0
        pitch = math.sin(t * 2.0 * math.pi) * math.radians(2.0)
        pb_chest.rotation_quaternion = Quaternion((1.0, 0.0, 0.0), pitch)
        pb_chest.keyframe_insert(data_path="rotation_quaternion", frame=frame)

        yaw_h = math.sin(t * 2.0 * math.pi) * math.radians(1.5)
        pb_head.rotation_quaternion = Quaternion((0.0, 0.0, 1.0), yaw_h)
        pb_head.keyframe_insert(data_path="rotation_quaternion", frame=frame)

        pb_uarm_l.rotation_quaternion = Quaternion((0.0, 1.0, 0.0), math.radians(2.0 * math.sin(t * math.pi)))
        pb_uarm_l.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        pb_uarm_r.rotation_quaternion = Quaternion((0.0, 1.0, 0.0), math.radians(-2.0 * math.sin(t * math.pi)))
        pb_uarm_r.keyframe_insert(data_path="rotation_quaternion", frame=frame)

    actions["idle"] = act_idle

    # -------------------------------------------------------------
    # CLIP 2: walk (30 frames, zancada bípeda en antifase)
    # -------------------------------------------------------------
    act_walk = bpy.data.actions.new(name="walk")
    act_walk.use_fake_user = True
    arm_obj.animation_data.action = act_walk

    pb_pelvis = arm_obj.pose.bones["Pelvis"]
    pb_thigh_l = arm_obj.pose.bones["Thigh_L"]
    pb_thigh_r = arm_obj.pose.bones["Thigh_R"]
    pb_shin_l = arm_obj.pose.bones["Shin_L"]
    pb_shin_r = arm_obj.pose.bones["Shin_R"]

    frames_walk = [1, 8, 15, 23, 30]
    for frame in frames_walk:
        phase = (frame - 1) / 29.0 * 2.0 * math.pi
        # Zancada muslos
        thigh_l_pitch = math.sin(phase) * math.radians(25.0)
        thigh_r_pitch = -thigh_l_pitch
        pb_thigh_l.rotation_quaternion = Quaternion((1.0, 0.0, 0.0), thigh_l_pitch)
        pb_thigh_l.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        pb_thigh_r.rotation_quaternion = Quaternion((1.0, 0.0, 0.0), thigh_r_pitch)
        pb_thigh_r.keyframe_insert(data_path="rotation_quaternion", frame=frame)

        # Flexión rodillas (solo hacia atrás)
        shin_l_pitch = max(0.0, math.sin(phase - 0.5) * math.radians(45.0))
        shin_r_pitch = max(0.0, -math.sin(phase - 0.5) * math.radians(45.0))
        pb_shin_l.rotation_quaternion = Quaternion((1.0, 0.0, 0.0), shin_l_pitch)
        pb_shin_l.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        pb_shin_r.rotation_quaternion = Quaternion((1.0, 0.0, 0.0), shin_r_pitch)
        pb_shin_r.keyframe_insert(data_path="rotation_quaternion", frame=frame)

        # Brazos en contrafase
        pb_uarm_l.rotation_quaternion = Quaternion((1.0, 0.0, 0.0), -thigh_l_pitch * 0.8)
        pb_uarm_l.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        pb_uarm_r.rotation_quaternion = Quaternion((1.0, 0.0, 0.0), -thigh_r_pitch * 0.8)
        pb_uarm_r.keyframe_insert(data_path="rotation_quaternion", frame=frame)

        # Rebote pélvico
        bounce = math.cos(phase * 2.0) * 0.02
        pb_pelvis.location = (0.0, 0.0, bounce)
        pb_pelvis.keyframe_insert(data_path="location", frame=frame)

    actions["walk"] = act_walk

    # -------------------------------------------------------------
    # CLIP 3: turn (30 frames, giro de torso y pivoteo)
    # -------------------------------------------------------------
    act_turn = bpy.data.actions.new(name="turn")
    act_turn.use_fake_user = True
    arm_obj.animation_data.action = act_turn

    pb_spine = arm_obj.pose.bones["Spine"]
    for frame in [1, 10, 20, 30]:
        t = (frame - 1) / 29.0
        yaw = math.sin(t * 2.0 * math.pi) * math.radians(20.0)
        pb_pelvis.rotation_quaternion = Quaternion((0.0, 0.0, 1.0), yaw * 0.5)
        pb_pelvis.keyframe_insert(data_path="rotation_quaternion", frame=frame)

        pb_spine.rotation_quaternion = Quaternion((0.0, 0.0, 1.0), yaw * 0.5)
        pb_spine.keyframe_insert(data_path="rotation_quaternion", frame=frame)

        pb_head.rotation_quaternion = Quaternion((0.0, 0.0, 1.0), yaw * 0.8)
        pb_head.keyframe_insert(data_path="rotation_quaternion", frame=frame)

    actions["turn"] = act_turn

    # -------------------------------------------------------------
    # CLIP 4: react (45 frames, sobresalto y postura de alerta)
    # -------------------------------------------------------------
    act_react = bpy.data.actions.new(name="react")
    act_react.use_fake_user = True
    arm_obj.animation_data.action = act_react

    pb_jaw = arm_obj.pose.bones["Jaw"]
    pb_farm_l = arm_obj.pose.bones["Forearm_L"]
    pb_farm_r = arm_obj.pose.bones["Forearm_R"]

    for frame in [1, 10, 25, 45]:
        t = (frame - 1) / 44.0
        # Agacharse levemente
        pb_pelvis.location = (0.0, 0.0, -0.06 * math.sin(min(1.0, t * 2.5) * math.pi * 0.5))
        pb_pelvis.keyframe_insert(data_path="location", frame=frame)

        # Brazos en guardia defensiva
        arm_up = math.radians(40.0 * min(1.0, t * 2.0))
        pb_uarm_l.rotation_quaternion = Quaternion((1.0, 0.0, 0.0), -arm_up) * Quaternion((0.0, 1.0, 0.0), math.radians(20.0))
        pb_uarm_l.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        pb_uarm_r.rotation_quaternion = Quaternion((1.0, 0.0, 0.0), -arm_up) * Quaternion((0.0, 1.0, 0.0), math.radians(-20.0))
        pb_uarm_r.keyframe_insert(data_path="rotation_quaternion", frame=frame)

        pb_farm_l.rotation_quaternion = Quaternion((1.0, 0.0, 0.0), math.radians(60.0 * min(1.0, t * 2.0)))
        pb_farm_l.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        pb_farm_r.rotation_quaternion = Quaternion((1.0, 0.0, 0.0), math.radians(60.0 * min(1.0, t * 2.0)))
        pb_farm_r.keyframe_insert(data_path="rotation_quaternion", frame=frame)

        # Mirada de alarma izquierda/derecha
        yaw_h = math.sin(t * 3.0 * math.pi) * math.radians(28.0)
        pb_head.rotation_quaternion = Quaternion((0.0, 0.0, 1.0), yaw_h)
        pb_head.keyframe_insert(data_path="rotation_quaternion", frame=frame)

        # Descenso de mandíbula en alarma
        jaw_drop = math.radians(12.0 * math.sin(min(1.0, t * 2.0) * math.pi * 0.5))
        pb_jaw.rotation_quaternion = Quaternion((1.0, 0.0, 0.0), jaw_drop)
        pb_jaw.keyframe_insert(data_path="rotation_quaternion", frame=frame)

    actions["react"] = act_react

    # Dejar activa la acción 'idle' por defecto
    arm_obj.animation_data.action = act_idle
    return actions


def export_avatar(name, mesh_obj, arm_obj, out_dir):
    os.makedirs(out_dir, exist_ok=True)
    base_name = f"{name}_PLACEHOLDER"

    # Seleccionar mesh y armature
    bpy.ops.object.select_all(action='DESELECT')
    arm_obj.select_set(True)
    mesh_obj.select_set(True)
    bpy.context.view_layer.objects.active = arm_obj

    # 1. Exportar GLB (con skins, animaciones y morph targets)
    glb_path = os.path.join(out_dir, f"{base_name}.glb")
    bpy.ops.export_scene.gltf(
        filepath=glb_path,
        export_format='GLB',
        export_morph=True,
        export_animations=True,
        export_animation_mode='ACTIONS',
        export_all_influences=True
    )

    # 2. Exportar FBX
    fbx_path = os.path.join(out_dir, f"{base_name}.fbx")
    bpy.ops.export_scene.fbx(
        filepath=fbx_path,
        use_selection=True,
        bake_anim=True
    )

    # 3. Exportar OBJ / MTL (solo geometría de malla)
    bpy.ops.object.select_all(action='DESELECT')
    mesh_obj.select_set(True)
    bpy.context.view_layer.objects.active = mesh_obj
    obj_path = os.path.join(out_dir, f"{base_name}.obj")
    bpy.ops.wm.obj_export(
        filepath=obj_path,
        export_selected_objects=True,
        export_materials=True
    )

    # 4. Generar manifest JSON de validación
    manifest_path = os.path.join(out_dir, f"{base_name}_manifest.json")
    bone_names = [b[0] for b in BONES_SPEC]
    poly_count = len(mesh_obj.data.polygons)
    tri_count = sum(len(p.vertices) - 2 for p in mesh_obj.data.polygons)
    vert_count = len(mesh_obj.data.vertices)

    manifest_data = {
        "avatar_name": name,
        "asset_name": base_name,
        "bones_count": len(bone_names),
        "bones": bone_names,
        "has_jaw_bone": "Jaw" in bone_names,
        "shape_keys_count": len(VISEMES),
        "shape_keys": VISEMES,
        "clips_count": 4,
        "clips": ["idle", "walk", "turn", "react"],
        "geometry": {
            "vertices": vert_count,
            "polygons": poly_count,
            "triangles": tri_count,
            "has_uvs": len(mesh_obj.data.uv_layers) > 0,
            "materials_count": len(mesh_obj.data.materials)
        },
        "files": {
            "glb": os.path.basename(glb_path),
            "fbx": os.path.basename(fbx_path),
            "obj": os.path.basename(obj_path),
            "mtl": os.path.basename(obj_path).replace(".obj", ".mtl")
        }
    }

    with open(manifest_path, 'w', encoding='utf-8') as f:
        json.dump(manifest_data, f, indent=2)

    print(f"[Placeholder Generator] Avatar '{name}' exportado exitosamente en: {out_dir}")
    print(f"  -> GLB: {os.path.basename(glb_path)} ({os.path.getsize(glb_path)} bytes)")
    print(f"  -> FBX: {os.path.basename(fbx_path)} ({os.path.getsize(fbx_path)} bytes)")
    print(f"  -> OBJ: {os.path.basename(obj_path)} ({os.path.getsize(obj_path)} bytes)")
    print(f"  -> Manifest: {os.path.basename(manifest_path)}")


def main():
    # Extraer argumentos tras '--'
    argv = sys.argv
    if "--" in argv:
        args_to_parse = argv[argv.index("--") + 1:]
    else:
        args_to_parse = []

    parser = argparse.ArgumentParser(description="Generador de Avatares Placeholder 3D para el Gemelo Digital")
    parser.add_argument("--seed", type=int, default=42, help="Semilla pseudoaleatoria")
    parser.add_argument("--out", type=str, default="assets/avatars/placeholder", help="Directorio de salida")
    args = parser.parse_args(args_to_parse)

    random.seed(args.seed)

    # 5 integrantes del equipo de Joserh Kent:
    profiles = [
        # (Nombre, Altura (m), Escala Ancho, Color Camisa RGB, Color Pantalón RGB)
        ("joserh",  1.78, 1.02, (0.10, 0.78, 0.88), (0.18, 0.22, 0.38)), # Joserh Kent (Líder) - Cyan
        ("jean",    1.83, 1.08, (0.95, 0.52, 0.12), (0.20, 0.20, 0.24)), # Jean Pierre - Naranja
        ("joaquin", 1.72, 0.94, (0.75, 0.25, 0.82), (0.12, 0.12, 0.16)), # Joaquin Charcape - Púrpura
        ("alex",    1.75, 1.00, (0.28, 0.86, 0.25), (0.42, 0.38, 0.30)), # Alex Velasquez - Verde lima
        ("arnold",  1.68, 1.04, (0.96, 0.82, 0.15), (0.22, 0.28, 0.45)), # Arnold Vasquez - Amarillo oro
    ]

    print(f"\n========================================================")
    print(f"[Placeholder Generator] Generando 5 Avatares en: {args.out}")
    print(f"========================================================")

    for name, height, width_scale, shirt_col, pants_col in profiles:
        clean_scene()
        height_scale = height / 1.75

        # 1. Crear Armature con 22 huesos (incluyendo 'Jaw')
        arm_obj = build_armature(height_scale, width_scale)

        # 2. Crear Malla Humanoide y localizar vértices de boca
        mesh_obj, mouth_indices, jaw_indices = create_avatar_mesh(name, height_scale, width_scale, shirt_col, pants_col)

        # 3. Vincular Skinning Weights suaves a los 22 huesos
        bind_skin_weights(mesh_obj, arm_obj, height_scale, width_scale)

        # 4. Crear los 8 Shape Keys de Visemas
        create_viseme_shape_keys(mesh_obj, mouth_indices, jaw_indices)

        # 5. Crear los 4 Clips de Animación (idle, walk, turn, react)
        create_actions(arm_obj)

        # 6. Exportar GLB, FBX, OBJ, MTL y Manifest JSON
        export_avatar(name, mesh_obj, arm_obj, args.out)

    print(f"\n[Placeholder Generator] Proceso culminado con éxito para los 5 avatares.")


if __name__ == "__main__":
    main()
