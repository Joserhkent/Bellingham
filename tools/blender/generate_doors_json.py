import bpy
import json
from mathutils import Vector
from pathlib import Path

blend_path = Path("assets/models/Facultad_UNT.blend").resolve()
print(f"[Doors-Gen] Abriendo {blend_path}...")

scene = bpy.data.scenes.get("UNT_FACULTAD")
if not scene:
    scene = bpy.context.scene

doors_data = []

# Portal groupings and custom parameters
door_objs = [o for o in bpy.data.objects if o.name.startswith("DOOR_") and ("HOJA" in o.name or "REJA" in o.name) and "VIDRIO" not in o.name]

for o in sorted(door_objs, key=lambda x: x.name):
    name = o.name
    
    # Calculate world bounds in Blender
    bbox = [o.matrix_world @ Vector(c) for c in o.bound_box]
    min_c = [min(c[i] for c in bbox) for i in range(3)]
    max_c = [max(c[i] for c in bbox) for i in range(3)]
    dx = max_c[0] - min_c[0]
    dy = max_c[1] - min_c[1]
    dz = max_c[2] - min_c[2]
    
    spans_y = (dy > dx)
    width = dy if spans_y else dx
    height = dz
    
    # Determine floor
    z_mid = (min_c[2] + max_c[2]) * 0.5
    if z_mid >= 7.0:
        floor = 3
    elif z_mid >= 3.0:
        floor = 2
    else:
        floor = 1

    # Base portal id
    portal_id = name
    for sfx in ["_HOJA_1", "_HOJA_2", "_HOJA", "_0", "_1"]:
        if portal_id.endswith(sfx):
            portal_id = portal_id[:-len(sfx)]
            break
            
    # Unify terrace rejas under one portal
    if "REJA_TERRAZA" in portal_id:
        portal_id = "DOOR_P3_REJA_TERRAZA"

    # Default sign and open angle
    sign = 1.0
    open_angle = 1.501
    initial_yaw = 0.0
    
    # Orientation: if door spans along Y in Blender, in OpenGL it runs along Z
    if spans_y:
        initial_yaw = 1.5707963
        
    # Hinge calculation
    # For double doors:
    # Leaf 1 (HOJA_1 / _0) hinges on the EXTERIOR outer jamb (min) and swings outward/inward
    # Leaf 2 (HOJA_2 / _1) hinges on the EXTERIOR opposite jamb (max) and swings symmetrically
    is_leaf_1 = ("HOJA_1" in name or name.endswith("_0"))
    is_leaf_2 = ("HOJA_2" in name or (name.endswith("_1") and "HOJA_1" not in name))

    if not spans_y:
        if is_leaf_2:
            hinge = [max_c[0], (min_c[1] + max_c[1]) * 0.5, min_c[2]]
            sign = -1.0
            open_angle = -1.501
        elif is_leaf_1:
            hinge = [min_c[0], (min_c[1] + max_c[1]) * 0.5, min_c[2]]
            sign = 1.0
            open_angle = 1.501
        else:
            # Single door
            if "DIRECCION_ESCUELA" in name:
                hinge = [min_c[0], (min_c[1] + max_c[1]) * 0.5, min_c[2]]
                sign = -1.0
                open_angle = -1.536
            else:
                hinge = [min_c[0], (min_c[1] + max_c[1]) * 0.5, min_c[2]]
                sign = 1.0
                open_angle = 1.536
    else:
        # Spans along Y (Entrance/Exit doors):
        # Leaf 1 hinges on the south outer frame (min_y)
        # Leaf 2 hinges on the north outer frame (max_y)
        if is_leaf_2:
            hinge = [(min_c[0] + max_c[0]) * 0.5, max_c[1], min_c[2]]
            sign = -1.0
            open_angle = -1.501
        else:
            hinge = [(min_c[0] + max_c[0]) * 0.5, min_c[1], min_c[2]]
            sign = 1.0
            open_angle = 1.501

    # Special adjustments for terrace gates:
    if "REJA_TERRAZA" in name:
        if name.endswith("_0"):
            hinge = [7.35, 13.80, 8.0]
            width = 0.775
            sign = 1.0
            open_angle = 1.5708
        else:
            hinge = [8.95, 13.80, 8.0]
            width = 0.775
            sign = -1.0
            open_angle = -1.5708

    doors_data.append({
        "name": name,
        "portal_id": portal_id,
        "floor": floor,
        "hinge_world_blender": [round(hinge[0], 4), round(hinge[1], 4), round(hinge[2], 4)],
        "width": round(width, 3),
        "height": round(height, 3),
        "initial_yaw": round(initial_yaw, 4),
        "sign": sign,
        "open_rotation_z": round(open_angle, 4)
    })

# Calibrar ancho de hojas dobles para cierre hermético vano a vano
portals_dict = {}
for d in doors_data:
    portals_dict.setdefault(d["portal_id"], []).append(d)

for pid, pleaves in portals_dict.items():
    if len(pleaves) == 2:
        h1 = pleaves[0]["hinge_world_blender"]
        h2 = pleaves[1]["hinge_world_blender"]
        span = ((h1[0]-h2[0])**2 + (h1[1]-h2[1])**2)**0.5
        if span > 0.5:
            calibrated_width = round(span * 0.505, 3)
            pleaves[0]["width"] = calibrated_width
            pleaves[1]["width"] = calibrated_width

out_json = Path("assets/data/doors.json").resolve()
with open(out_json, "w", encoding="utf-8") as f:
    json.dump(doors_data, f, indent=2)

print(f"[Doors-Gen] Exportadas {len(doors_data)} hojas de puertas a {out_json}")
