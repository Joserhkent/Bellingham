import bpy
from mathutils import Vector

blend_path = "assets/models/Facultad_UNT.blend"
print(f"[Fix] Opening {blend_path}...")

# 1. REMOVE BLACK MONOLITH RACKS IN CLASSROOMS
racks_to_remove = [
    "P3_LAB_B_MODULAR_RACK_RED",
    "P3_LAB_C_RACK_RED",
    "HAZARD_FIRE_P3_LAB_A_RACK",
    "HAZARD_FIRE_P3_LAB_B_MODULAR_RACK",
    "HAZARD_FIRE_P3_LAB_C_RACK"
]
for rname in racks_to_remove:
    obj = bpy.data.objects.get(rname)
    if obj:
        print(f"[Fix] Removing rack object: {rname}")
        bpy.data.objects.remove(obj, do_unlink=True)

# 2. FIX FLOATING PLAQUES AND REMOVE PLACA FROM DOORWAY
# Wall face facing corridor (-Y) is at Y = 12.75.
# Plaque thickness is 0.055, so placing plaque center at Y = 12.722 puts its back at 12.75 (flush with wall).
# Text placed at Y = 12.690.
plaque_x_map = {
    "PLACA_EGRESADOS.004": 26.50, # Moved away from door at X=30.45
}

for o in bpy.data.objects:
    if o.name.startswith("PLACA_EGRESADOS"):
        if "TXT" in o.name:
            o.location.y = 12.690
            base_name = o.name.replace("_TXT", "")
            if base_name in plaque_x_map:
                o.location.x = plaque_x_map[base_name]
                print(f"[Fix] Relocated text {o.name} to X={o.location.x}")
        else:
            o.location.y = 12.722
            if o.name in plaque_x_map:
                o.location.x = plaque_x_map[o.name]
                print(f"[Fix] Relocated plaque {o.name} to X={o.location.x}")

# 3. BUILD MISSING WALL ON 3RD FLOOR (Landing -> Direccion de Escuela)
# Gap is at Y = 9.125, from X = 8.95 (stair pillar) to X = 12.0 (entrance jamb), Z from 8.0 to 11.7 (height 3.7m)
col_p3 = bpy.data.collections.get("04_PISO3_INFORMATICA")
if not col_p3:
    col_p3 = bpy.context.scene.collection

wall_name = "P3_MURO_ACCESO_ESCUELA"
existing_wall = bpy.data.objects.get(wall_name)
if not existing_wall:
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=(0, 0, 0))
    wall_obj = bpy.context.active_object
    wall_obj.name = wall_name
    # Dimension: X length = 12.0 - 8.95 = 3.05m, Y thickness = 0.25m, Z height = 3.70m
    # Center: X = 10.475, Y = 9.125, Z = 8.0 + 3.7/2 = 9.85
    wall_obj.location = Vector((10.475, 9.125, 9.85))
    wall_obj.scale = Vector((3.05, 0.25, 3.70))
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    
    # Assign material from another wall (e.g. P3_GALERIA_MURO)
    ref_wall = bpy.data.objects.get("P3_GALERIA_MURO")
    if ref_wall and ref_wall.data.materials:
        wall_obj.data.materials.append(ref_wall.data.materials[0])
    
    # Link to collection
    for c in list(wall_obj.users_collection):
        c.objects.unlink(wall_obj)
    col_p3.objects.link(wall_obj)
    print(f"[Fix] Created missing wall {wall_name} at {wall_obj.location} dim={wall_obj.dimensions}")
else:
    print(f"[Fix] Wall {wall_name} already exists.")

# 4. SAVE BLENDER FILE
bpy.ops.wm.save_mainfile(filepath=blend_path)
print(f"[Fix] Saved {blend_path} successfully.")
