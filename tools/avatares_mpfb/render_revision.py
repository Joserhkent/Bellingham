"""Render de revisión (cuerpo de frente, 3/4 y primer plano del rostro) de un .blend o .glb del pipeline.

    blender -b <archivo.blend> -P tools/avatares_mpfb/render_revision.py -- <salida_prefijo> [visema] [clip:frame]
    blender -b -P tools/avatares_mpfb/render_revision.py -- <salida_prefijo> --glb assets/avatars/x.glb
Usa EEVEE con luz de estudio; el personaje mira hacia -Y.
"""
import math
import sys

import bpy
from mathutils import Vector

a = sys.argv[sys.argv.index("--") + 1:]
salida = a[0]
if "--glb" in a:
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=a[a.index("--glb") + 1])
    # El GLB se exporta mirando a -Z glTF (+Y Blender) para el motor; la cámara de revisión espera -Y (MPFB)
    import math
    for o in bpy.context.scene.objects:
        if o.parent is None:
            o.rotation_mode = "XYZ"
            o.rotation_euler.z += math.pi
visema = next((x for x in a[1:] if x.startswith("viseme_")), None)
clip = next((x for x in a[1:] if ":" in x), None)

sc = bpy.context.scene
for o in [o for o in sc.objects if o.type in ("CAMERA", "LIGHT")]:
    bpy.data.objects.remove(o, do_unlink=True)
mallas = [o for o in sc.objects if o.type == "MESH" and o.visible_get()]
if visema:
    for o in mallas:
        if o.data.shape_keys and visema in o.data.shape_keys.key_blocks:
            o.data.shape_keys.key_blocks[visema].value = 1.0
if clip:
    nombre, f = clip.split(":")
    arm = next(o for o in sc.objects if o.type == "ARMATURE")
    if arm.animation_data and arm.animation_data.nla_tracks:
        for t in arm.animation_data.nla_tracks:
            t.mute = True
    act = next(x for x in bpy.data.actions if x.name.split(".")[0] == nombre or nombre in x.name)
    arm.animation_data_create().action = act
    if hasattr(arm.animation_data, "action_slot") and act.slots:
        arm.animation_data.action_slot = act.slots[0]
    sc.frame_set(int(f))
bpy.context.view_layer.update()
dg = bpy.context.evaluated_depsgraph_get()
pts = []
for o in mallas:
    ev = o.evaluated_get(dg)
    pts += [ev.matrix_world @ Vector(c) for c in ev.bound_box]
zmin, zmax = min(p.z for p in pts), max(p.z for p in pts)
h = zmax - zmin
frente = -1.0
try:
    sc.render.engine = "BLENDER_EEVEE_NEXT"
except TypeError:
    sc.render.engine = "BLENDER_EEVEE"
sc.render.film_transparent = False
w = bpy.data.worlds.new("w") if not sc.world else sc.world
sc.world = w
w.use_nodes = True
bg = next(n for n in w.node_tree.nodes if n.type == "BACKGROUND")
bg.inputs[0].default_value = (0.35, 0.37, 0.4, 1)
bg.inputs[1].default_value = 0.8
for nombre, rot, en in (("key", (55, 0, -35), 3.5), ("fill", (60, 0, 50), 1.5), ("rim", (40, 0, 170), 2.5)):
    l = bpy.data.objects.new(nombre, bpy.data.lights.new(nombre, "SUN"))
    l.data.energy = en
    l.rotation_euler = [math.radians(r) for r in rot]
    sc.collection.objects.link(l)
cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
sc.collection.objects.link(cam)
sc.camera = cam
sc.render.resolution_x, sc.render.resolution_y = 600, 900
vistas = [("cuerpo", (0, frente * 4.2, zmin + h * 0.55), zmin + h * 0.5, 50),
          ("tres_cuartos", (2.4, frente * 3.4, zmin + h * 0.6), zmin + h * 0.5, 50),
          ("rostro", (0.18, frente * 0.75, zmax - 0.10), zmax - 0.12, 85)]
for nombre, loc, zt, lens in vistas:
    cam.location = loc
    cam.data.lens = lens
    cam.rotation_euler = (Vector((0, 0, zt)) - cam.location).to_track_quat("-Z", "Y").to_euler()
    sc.render.filepath = f"{salida}_{nombre}.png"
    bpy.ops.render.render(write_still=True)
print("[render] listo", salida)
