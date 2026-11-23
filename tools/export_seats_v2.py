# Exporta anclajes de asiento corregidos desde Facultad_UNT.blend (solo LECTURA del .blend).
#   blender -b assets/models/Facultad_UNT.blend   (el .blend del que se exportó pabellon_informatica_p3.obj)
#   --python tools/export_seats_v2.py -- assets/data/seats_v2.json
#
# Corrige lo que hacía export_seats_json.py (que no se modifica):
#  - el asiento se localiza por GEOMETRÍA (plano horizontal más grande entre 0.38 y 0.56 m), no con +0.38 en X mundial;
#  - el offset se transforma con matrix_world (respeta la rotación de cada mueble);
#  - la orientación sale del propio mueble: del asiento hacia el tablero (0.68-0.85 m), no un yaw fijo de 90°;
#  - incluye los escritorios docentes (DOCENTE / ESCRITORIO), que antes se ignoraban;
#  - las bancas generan un anclaje cada ~0.6 m a lo largo; su orientación la resuelve el motor con la malla de navegación.
# Salida en coordenadas OpenGL: (x, y, z)_gl = (x, z, -y)_blender.
import bpy, json, sys, math
from mathutils import Vector

out_path = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "seats_v2.json"
KINDS = (("DOCENTE", "teacher"), ("ESCRITORIO", "teacher"), ("CARPETA", "desk"), ("BANCA", "bench"))


def kind_of(name):
    n = name.upper()
    for key, kind in KINDS:
        if key in n:
            return kind
    return None


def planes(obj):
    """Planos horizontales hacia arriba agrupados por altura local (cm): [z, área, centroide local]."""
    acc = {}
    for p in obj.data.polygons:
        if p.normal.z > 0.95:
            z = round(p.center.z, 2)
            a = acc.setdefault(z, [0.0, Vector((0, 0, 0))])
            a[0] += p.area
            a[1] += p.center * p.area
    res = []
    for z, (area, c) in acc.items():
        if area > 0.01:
            res.append((z, area, c / area))
    return res


def best(pl, lo, hi):
    cand = [p for p in pl if lo <= p[0] <= hi]
    if not cand:
        return None
    # combinar planos casi coplanares (±2 cm) alrededor del de mayor área
    top = max(cand, key=lambda p: p[1])
    group = [p for p in cand if abs(p[0] - top[0]) <= 0.025]
    area = sum(p[1] for p in group)
    c = sum((p[2] * p[1] for p in group), Vector((0, 0, 0))) / area
    z = max(p[0] for p in group)
    return Vector((c.x, c.y, z)), area


def to_gl(v):
    return [round(v.x, 4), round(v.z, 4), round(-v.y, 4)]


seats = []
skipped = []
for obj in bpy.data.objects:
    if obj.type != "MESH":
        continue
    kind = kind_of(obj.name)
    if not kind:
        continue
    pl = planes(obj)
    seat = best(pl, 0.38, 0.56)
    if not seat:
        skipped.append(obj.name)
        continue
    seat_local, _ = seat
    M = obj.matrix_world
    R = M.to_3x3()
    floor_z = (M @ Vector((seat_local.x, seat_local.y, 0.0))).z
    entries = []
    if kind == "bench":
        # eje largo del banco en local = eje de mayor dimensión de la malla
        xs = [v.co.x for v in obj.data.vertices]
        ys = [v.co.y for v in obj.data.vertices]
        along_x = (max(xs) - min(xs)) >= (max(ys) - min(ys))
        length = (max(xs) - min(xs)) if along_x else (max(ys) - min(ys))
        n = max(1, int(length // 0.6))
        for i in range(n):
            t = (i + 0.5) / n - 0.5
            off = Vector((t * length, 0, 0)) if along_x else Vector((0, t * length, 0))
            entries.append((seat_local + off, None))
        axis = R @ (Vector((1, 0, 0)) if along_x else Vector((0, 1, 0)))
    else:
        desk = best(pl, 0.68, 0.85)
        facing = None
        if desk:
            d = desk[0] - seat_local
            d.z = 0
            if d.length > 0.05:
                facing = (R @ d).normalized()
        entries.append((seat_local, facing))
        axis = None
    for i, (p_local, facing) in enumerate(entries):
        pw = M @ p_local
        e = {
            "name": obj.name if len(entries) == 1 else f"{obj.name}#{i + 1}",
            "object": obj.name,
            "type": kind,
            "pos": to_gl(pw),                        # centro de la superficie del asiento
            "floor_y": round(floor_z, 4),            # cota del piso bajo el asiento (GL y)
            "seat_height": round(pw.z - floor_z, 4),
        }
        if facing is not None:
            e["facing"] = [round(facing.x, 4), round(-facing.y, 4)]   # (x, z) en GL
            e["yaw_deg"] = round(math.degrees(math.atan2(facing.x, -facing.y)), 2)   # convención +Z adelante
        if axis is not None:
            a = axis.normalized()
            e["bench_axis"] = [round(a.x, 4), round(-a.y, 4)]
        seats.append(e)

counts = {}
for s in seats:
    counts[s["type"]] = counts.get(s["type"], 0) + 1
json.dump({"source": bpy.data.filepath, "convention": "OpenGL Y arriba; facing=(x,z) unitario; yaw_deg con +Z adelante",
           "counts": counts, "skipped": skipped, "seats": seats}, open(out_path, "w"), indent=1, ensure_ascii=False)
print("SEATS_V2", counts, "omitidos", len(skipped), "->", out_path)
