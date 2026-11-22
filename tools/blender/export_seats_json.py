import bpy
import json
from pathlib import Path

blend_path = Path("assets/models/Facultad_UNT.blend").resolve()
print(f"[Seats-Gen] Abriendo {blend_path}...")

scene = bpy.data.scenes.get("UNT_FACULTAD")
if not scene:
    scene = bpy.context.scene

seats = []

for o in scene.objects:
    name_u = o.name.upper()
    if any(k in name_u for k in ["BANCA", "CARPETA", "SILLA"]):
        loc = o.location
        if "BANCA" in name_u:
            # Hallway benches: face +Z (towards corridor center), seat height 0.50
            yaw = 180.0 if abs(o.rotation_euler.z) < 0.1 else 90.0
            gl_pos = [round(loc.x, 3), round(loc.z, 3), round(-loc.y, 3)]
            seat_type = "bench"
            seat_height = 0.50
        else:
            # Classroom desks/chairs: chair seat is at +0.38m in Blender X
            chair_x = loc.x + 0.38
            gl_pos = [round(chair_x, 3), round(loc.z, 3), round(-loc.y, 3)]
            yaw = 90.0
            seat_type = "desk"
            seat_height = 0.45

        seats.append({
            "name": o.name,
            "type": seat_type,
            "pos": gl_pos,
            "yaw": yaw,
            "seat_height": seat_height
        })

out_json = Path("assets/data/seats.json").resolve()
with open(out_json, "w", encoding="utf-8") as f:
    json.dump(seats, f, indent=2)

print(f"[Seats-Gen] Exportados {len(seats)} asientos a {out_json}")
