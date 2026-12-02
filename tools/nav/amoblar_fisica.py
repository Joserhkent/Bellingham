"""Amuebla los pisos 1 y 2 del pabellón y sincroniza OBJ, colisiones, puertas y malla.

Ejecutar desde cualquier carpeta con Python 3. Conserva la geometría anterior al
marcador del OBJ y modifica solo las celdas de los ambientes inferiores.
"""
import json
import math
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DATA = ROOT / "assets/data"
MODEL = ROOT / "assets/models/pabellon_informatica_p3.obj"
MARKER = b"\n# GEOMETRIA_FISICA_P1_P2\n"
PREFIX = "FISICA_INTERIOR_"
WALL = 0.25
UPPER_FACADES = {-1: (9.255, 9.49), 1: (13.755, 13.99)}
DOOR_WIDTH = 1.50
DOOR_HEIGHT = 2.55
CELL = 0.25
CLEARANCE = 0.42
PAINT_LINE = 1.17


def read(name):
    return json.loads((DATA / (name + ".json")).read_text(encoding="utf-8"))


def write(name, data, compact=False):
    path = DATA / (name + ".json")
    path.write_text(json.dumps(data, ensure_ascii=False, indent=None if compact else 2,
                               separators=(",", ":") if compact else None) + "\n", encoding="utf-8")


def bounds(box):
    x0, x1, z0, z1, y0, y1 = box
    return [x0, y0, -z1], [x1, y1, -z0]


def subtract_box(box, cutter):
    """Split a box around the volume already occupied by another solid."""
    overlap = tuple(value for axis in (0, 2, 4)
                    for value in (max(box[axis], cutter[axis]),
                                  min(box[axis+1], cutter[axis+1])))
    if any(overlap[i+1] - overlap[i] < 1e-6 for i in (0, 2, 4)):
        yield box
        return
    core = list(box)
    for i in (0, 2, 4):
        for end, outer in ((i+1, i), (i, i+1)):
            if abs(core[outer] - overlap[outer]) > 1e-6:
                piece = core.copy()
                piece[end] = overlap[outer]
                yield tuple(piece)
        core[i:i+2] = overlap[i:i+2]


def add_obj_box(lines, offset, uv_offset, box):
    lo, hi = bounds(box)
    x, y, z = lo
    X, Y, Z = hi
    points = ((x,y,z), (X,y,z), (X,y,Z), (x,y,Z),
              (x,Y,z), (X,Y,z), (X,Y,Z), (x,Y,Z))
    for point in points:
        lines.append("v " + " ".join(f"{value:.5f}" for value in point))
    for face in ((0,1,2,3), (4,7,6,5), (0,4,5,1), (1,5,6,2), (2,6,7,3), (3,7,4,0)):
        axes = sorted(range(3), key=lambda a: max(points[i][a] for i in face) -
                      min(points[i][a] for i in face), reverse=True)[:2]
        for i in face:
            lines.append("vt " + " ".join(f"{points[i][a]:.5f}" for a in axes))
        lines.append("f " + " ".join(f"{offset + i + 1}/{uv_offset + j + 1}"
                                     for j,i in enumerate(face)))
        uv_offset += 4
    return offset + 8, uv_offset


def main():
    rooms = read("rooms")
    old_doors = read("doors")
    walls = [c for c in read("wall_colliders") if not c["name"].startswith(PREFIX)]
    graph = read("navigation_graph")
    lower = [r for r in rooms if r["floor"] in (1, 2)]
    assert len(lower) == 21
    door_ids = {"DOOR_" + r["id"] for r in lower}
    doors = [d for d in old_doors if d["portal_id"] not in door_ids]
    meshes = defaultdict(list)
    obstacles = defaultdict(list)
    previous_bounds = {r["id"]: r["bounds_m"][:2] for r in lower}
    building_supplied = tuple(walls)
    dividers = set()

    columns = defaultdict(list)
    for column in building_supplied:
        name = column["name"]
        if not name.startswith(("P1_COLUMNA", "P2_COLUMNA")):
            continue
        f = int(name[1])
        lo, hi = column["min"], column["max"]
        columns[f].append((lo[0], hi[0], -hi[2], -lo[2]))
        # Completar hasta el intradós únicamente cuando el pilar no llega a una viga.
        slab = 4 * (f - 1) + 3.75
        supported = any("VIGA" in beam["name"] and beam["min"][1] <= hi[1] + .045
                        and beam["max"][1] > hi[1] and
                        all(lo[a] < beam["max"][a] and hi[a] > beam["min"][a] for a in (0,2))
                        for beam in building_supplied)
        if not supported and hi[1] < slab - .05:
            meshes[(f, "MAT_CONCRETO_BEIGE")].append((*columns[f][-1], hi[1]-.008, slab))
        base = 4 * (f - 1)
        if lo[1] > base + .025:
            meshes[(f, "MAT_CONCRETO_BEIGE")].append((*columns[f][-1], base, lo[1]+.008))

    # Cotas de mobiliario tomadas de los colisionadores publicados del piso 3.
    template = next(w for w in walls if w["name"] == "P3_LAB_C_PUESTO_U_01_TABLERO")
    lab_w, lab_d = (round(template["max"][i] - template["min"][i], 3) for i in (0, 2))
    lab_h = round(template["max"][1] - 8, 3)
    classroom = next(w for w in walls if w["name"] == "P3_INFO_2_PUPITRE_3_4")
    class_w = round(classroom["max"][0] - classroom["min"][0], 3)
    class_d = round(classroom["max"][2] - classroom["min"][2], 3)

    structure_p2 = []
    for collider in building_supplied:
        if collider["name"].startswith(("P2_COLUMNA", "P2_VIGA")):
            lo, hi = collider["min"], collider["max"]
            structure_p2.append((lo[0], hi[0], -hi[2], -lo[2], lo[1], hi[1]))
    facade_p2 = []
    partitions_p2 = []

    def cream_p2(box, cutouts):
        pieces = [box]
        for cutter in cutouts:
            pieces = [part for piece in pieces for part in subtract_box(piece, cutter)]
        meshes[(2, "MAT_LAB_C_CREMA")].extend(pieces)

    def shape(room, suffix, material, box, solid=False):
        floor = room["floor"]
        if floor == 2 and suffix.startswith(("FACHADA_", "TABIQUE_", "DINTEL")):
            is_partition = suffix.startswith("TABIQUE_")
            cutouts = structure_p2
            if is_partition:
                partitions_p2.append(box)
            else:
                cream_p2(box, cutouts)
            if suffix.startswith("FACHADA_"):
                facade_p2.append(box)
            if not suffix.startswith("DINTEL"):
                x, X, z, Z, y, _ = box
                if suffix.startswith("TABIQUE_"):
                    trims = [(x-.015,x,z,Z,y,y+.105), (X,X+.015,z,Z,y,y+.105)]
                else:
                    trims = [(x,X,z-.015,z,y,y+.105), (x,X,Z,Z+.015,y,y+.105)]
                for trim in trims:
                    if is_partition:
                        partitions_p2.append(trim)
                    else:
                        cream_p2(trim, cutouts)
                    if suffix.startswith("FACHADA_"):
                        facade_p2.append(trim)
        elif suffix.startswith(("FACHADA_", "TABIQUE_", "DINTEL")):
            base = 4 * (floor - 1)
            line = base + PAINT_LINE
            if box[4] < line:
                meshes[(floor, "MAT_LAB_C_ZOCALO")].append((*box[:5], min(line, box[5])))
            if box[5] > line:
                meshes[(floor, "MAT_LAB_C_CREMA")].append((*box[:4], max(line, box[4]), box[5]))
        else:
            meshes[(floor, material)].append(box)
        if solid:
            low, high = bounds(box)
            name = PREFIX + room["id"] + "_" + suffix
            walls.append({"name": name, "min": low, "max": high, "no_step": True})
            if box[4] < 4*(floor-1)+1.60:
                obstacles[floor].append(box)

    structural_axes = {
        room_side: sorted({round((lo[0] + hi[0]) / 2, 3)
                           for column in building_supplied
                           if column["name"].startswith("P3_COLUMNA")
                           for lo, hi in [(column["min"], column["max"])]
                           if abs((lo[2] + hi[2]) / 2 - depth) < .35})
        for room_side, depth in ((-1, -9.375), (1, -13.875))
    }

    def snap_boundary(x, side):
        axes = structural_axes[side]
        closest = min(axes, key=lambda axis: abs(axis - x), default=x)
        return closest if abs(closest - x) <= .85 else x

    for room in lower:
        x0, x1, z0, z1, y, ceiling = room["bounds_m"]
        x0, x1 = (snap_boundary(x, room["side"]) for x in (x0, x1))
        entry_x, entry_z, _ = room.get("door_reference", room["door"])
        suffix = room["id"].split("_")[-1]
        on_right = room["side"] < 0
        if on_right and suffix == "1":
            # La fachada comienza más adentro que el límite provisional de la sala.
            x0 = 5.125
            entry_x = 6.50
        if room["floor"] == 2:
            face_min, face_max = UPPER_FACADES[room["side"]]
            entry_z = (face_min + face_max) / 2
            if room["side"] < 0:
                z1 = face_min
            else:
                z0 = face_max
        room["door_reference"] = [entry_x, entry_z, y]
        # Conserva los ejes de los pilares y ajusta el vano cuando se solapa con el área de paso.
        nearby = [(a,b) for a,b,c,d in columns[room["floor"]] if c < entry_z+.85 and d > entry_z-.85]
        if not x0 + 1.05 <= entry_x <= x1 - 1.05:
            entry_x = min(max(entry_x, x0 + 1.05), x1 - 1.05)
        for offset in (0.0, .25, -.25, .50, -.50, .75, -.75, 1.0, -1.0, 1.25, -1.25):
            center = entry_x + offset
            if x0+1.0 <= center <= x1-1.0 and all(
                b <= center-CLEARANCE-.025 or a >= center+CLEARANCE+.025 for a,b in nearby):
                entry_x = center
                break
        else:
            raise ValueError(f"No hay espacio libre entre pilares para {room['id']}")
        lab = suffix != "0" and not (on_right and suffix in ("1", "6"))
        room.update(bounds_m=[x0, x1, z0, z1, y, ceiling], door=[entry_x, entry_z, y],
                    type="physics_lab" if lab else "classroom", door_width=DOOR_WIDTH, estimated=True)
        if room["id"] != "P1_LAB_D_ELECTRONICA":
            side = "B" if on_right else "A"
            label = "LAB FÍSICA" if lab else "AULA FÍSICA"
            room["name"] = f"{label} P{room['floor']} {side}{suffix}"

        low_z, high_z = entry_z - WALL / 2, entry_z + WALL / 2
        if room["floor"] == 2:
            low_z, high_z = UPPER_FACADES[room["side"]]
        left, right = entry_x - DOOR_WIDTH / 2, entry_x + DOOR_WIDTH / 2
        shape(room,"FACHADA_IZQ","MAT_MURO_CREMA",(x0,left,low_z,high_z,y,ceiling),True)
        shape(room,"FACHADA_DER","MAT_MURO_CREMA",(right,x1,low_z,high_z,y,ceiling),True)
        shape(room,"DINTEL","MAT_MURO_CREMA",(left,right,low_z,high_z,y+DOOR_HEIGHT,ceiling),True)
        for x in (x0,x1):
            key = (room["floor"],room["side"],x)
            if key not in dividers:
                dividers.add(key)
                shape(room,f"TABIQUE_{x}","MAT_MURO_CREMA",
                      (x-WALL/2,x+WALL/2,
                       z0 if room["side"] < 0 else low_z,
                       high_z if room["side"] < 0 else z1,y,ceiling),True)
        portal = "DOOR_" + room["id"]
        into_room = room["side"]
        for number, x, sign in ((1,left,1),(2,right,-1)):
            doors.append({"name": f"{portal}_HOJA_{number}", "portal_id": portal, "floor": room["floor"],
                          "hinge_world_blender":[x,entry_z,y], "width":DOOR_WIDTH/2,
                          "height":DOOR_HEIGHT, "initial_yaw":0.0, "sign":sign,
                          "open_rotation_z":round(into_room * sign * math.pi/2, 7)})

        # El vano se recorre con ambas hojas abiertas. Reservar su huella para que A*
        # rodee la punta antes de dirigirse al umbral y no corte por el eje de la hoja.
        open_a, open_b = sorted((entry_z, entry_z + into_room * DOOR_WIDTH / 2))
        for hinge_x in (left, right):
            obstacles[room["floor"]].append((hinge_x-0.025,hinge_x+0.025,open_a,open_b,y,y+DOOR_HEIGHT))

        def across(depth):
            return entry_z + into_room * depth

        # El corredor dentro del aula, paralelo a la fachada, conecta el umbral con todos los pasillos.
        # Las mesas dobles mantienen el módulo exacto de 1,05 por 0,64 m del Lab C.
        desk_w, desk_d, height = (lab_w,lab_d,lab_h) if lab else (class_w,class_d,0.76)
        bank_w = 2 * desk_w
        depth = abs((z0 if on_right else z1) - entry_z)
        cols = max(1, int((x1-x0-1.8 + 1.38) // (bank_w+1.38)))
        left_margin = (x1-x0-(cols*bank_w+(cols-1)*1.38))/2
        rows = [d for d in (2.35,4.55,6.75) if d+0.9 < depth]
        for row, d in enumerate(rows):
            for col in range(cols):
                start_x = x0 + left_margin + col * (bank_w + 1.38)
                z_a, z_b = sorted((across(d-desk_d/2), across(d+desk_d/2)))
                seat_a, seat_b = sorted((across(d+.36), across(d+.77)))
                if any(a < start_x+bank_w+.2 and b > start_x-.2 and
                       c < max(z_b,seat_b)+.2 and d_ > min(z_a,seat_a)-.2
                       for a,b,c,d_ in columns[room["floor"]]):
                    continue
                shape(room,f"MESA_{row}_{col}","MAT_CARPETA_BLANCA",
                      (start_x,start_x+bank_w,z_a,z_b,y+height-0.04,y+height))
                for leg_x in (start_x+0.035,start_x+bank_w-0.085):
                    for leg_z in (z_a+0.035,z_b-0.085):
                        shape(room,"PATA","MAT_METAL_NEGRO",(leg_x,leg_x+0.05,leg_z,leg_z+0.05,y,y+height-0.04))
                low_seat, high_seat = sorted((across(d+0.36),across(d+0.77)))
                for seat_idx in (0,1):
                    seat = start_x + (seat_idx+0.5)*desk_w
                    shape(room,"TABURETE","MAT_MOBILIARIO_NEGRO",(seat-0.20,seat+0.20,low_seat,high_seat,y+0.42,y+0.46))
                    shape(room,"SOPORTE","MAT_METAL_NEGRO",(seat-0.055,seat+0.055,low_seat+0.15,high_seat-0.15,y,y+0.42))
                if lab and (row + col) % 2 == 0:
                    instrument = start_x + 0.26
                    mid_z = (z_a + z_b) / 2
                    shape(room,"EQUIPO","MAT_MOBILIARIO_NEGRO",
                          (instrument,instrument+0.28,mid_z-0.115,mid_z+0.115,y+height,y+height+0.135))
                    shape(room,"PANTALLA","MAT_PANTALLA",
                          (instrument+0.045,instrument+0.235,mid_z-0.080,mid_z+0.080,y+height+0.135,y+height+0.142))
                    shape(room,"SOPORTE_LAB","MAT_ALUMINIO",
                          (instrument+0.49,instrument+0.522,mid_z-0.02,mid_z+0.02,y+height,y+height+0.37))
                # Una envolvente conserva el espacio de ocupación de banco y asientos en A*.
                box = (start_x,start_x+bank_w,min(z_a,low_seat),max(z_b,high_seat),y,y+height)
                lo, hi = bounds(box)
                walls.append({"name":PREFIX+room["id"]+f"_BANCO_{row}_{col}","min":lo,"max":hi,"no_step":True})
                obstacles[room["floor"]].append(box)

        far = z0 if on_right else z1
        if lab:
            # Armario de instrumentos en el muro posterior, fuera de los pasillos secundarios.
            cx = x1-1.15
            ends = sorted((far-into_room*0.11,far-into_room*0.49))
            shape(room,"INSTRUMENTOS","MAT_MOBILIARIO_NEGRO",(cx-0.48,cx+0.48,*ends,y,y+1.40),True)
            for h in (0.42,0.84,1.23):
                shape(room,"ESTANTE","MAT_CARPETA_BLANCA",(cx-0.44,cx+0.44,*ends,y+h,y+h+0.04))

    for box in partitions_p2:
        cream_p2(box, structure_p2 + facade_p2)

    for c in building_supplied:
        low, high = c["min"], c["max"]
        for floor in (1,2):
            y = 4*(floor-1)
            if low[1] < y+1.60 and high[1] > y+0.24:
                obstacles[floor].append((low[0],high[0],-high[2],-low[2],low[1],high[1]))

    rooms_by_floor = {f:[r for r in lower if r["floor"] == f] for f in (1,2)}
    def rebuilt(x,z,f):
        return any(a <= x <= b and
                   (c <= z <= door+0.8 if side < 0 else door-0.8 <= z <= d)
                   for a,b,c,d,door,side in footprints.get(f, ()))

    footprints = {f:[(*r["bounds_m"][:4],r["door"][1],r["side"]) for r in rr]
                  for f,rr in rooms_by_floor.items()}
    retired_bounds = {f: [(min(r["bounds_m"][0], previous_bounds[r["id"]][0]),
                            max(r["bounds_m"][1], previous_bounds[r["id"]][1]),
                            *r["bounds_m"][2:4]) for r in rr] for f,rr in rooms_by_floor.items()}
    # La sala derecha más cercana al acceso se redujo para encajar con la fachada. Retirar
    # también sus celdas provisionales del lado exterior.
    def replace_cell(node):
        x,z,_ = node["p"]
        f = node["floor"]
        return node["kind"] == "floor" and f in (1,2) and (rebuilt(x,z,f) or any(a <= x <= b and c <= z <= d for a,b,c,d in retired_bounds[f]) or (3<=x<5.125 and 0.25<=z<9.25))

    edges = graph["edges"]
    protected = set(graph["exits"].values())
    for edge in edges:
        if edge[3].startswith("stairs"):
            protected.update(edge[:2])
    nodes, remap = [], {}
    for old,node in enumerate(graph["nodes"]):
        if old not in protected and replace_cell(node):
            continue
        remap[old] = len(nodes)
        nodes.append(node)

    def cell_key(node):
        x,z,_ = node["p"]
        return node["floor"],math.floor(x/CELL),math.floor(z/CELL)

    cells = {cell_key(n):i for i,n in enumerate(nodes) if n["kind"] == "floor"}
    new_ids = set()
    for floor in (1,2):
        solids = obstacles[floor]
        grid_buckets = defaultdict(list)
        for x0,x1,z0,z1,*_ in solids:
            for ix in range(math.floor((x0-CLEARANCE)/CELL),math.floor((x1+CLEARANCE)/CELL)+1):
                for iz in range(math.floor((z0-CLEARANCE)/CELL),math.floor((z1+CLEARANCE)/CELL)+1):
                    grid_buckets[ix,iz].append((x0,x1,z0,z1))
        for ix in range(20,344):
            x = (ix+0.5)*CELL
            for iz in range(1,87):
                z = (iz+0.5)*CELL
                key = floor,ix,iz
                if key in cells or not rebuilt(x,z,floor):
                    continue
                if any(math.hypot(max(a-x,0,x-b),max(c-z,0,z-d)) < CLEARANCE
                       for a,b,c,d in grid_buckets[ix,iz]):
                    continue
                cells[key] = len(nodes)
                new_ids.add(len(nodes))
                nodes.append({"p":[x,z,4*(floor-1)],"floor":floor,"kind":"floor"})

    result = [[remap[e[0]],remap[e[1]],*e[2:]] for e in edges if e[0] in remap and e[1] in remap]
    pairs = {tuple(sorted(e[:2])) for e in result}
    for floor, ix, iz in cells:
        a = cells[floor,ix,iz]
        if floor == 3:
            continue
        x,z,_ = nodes[a]["p"]
        for dx,dz in ((1,0),(0,1)):
            b = cells.get((floor,ix+dx,iz+dz))
            if b is None or (a not in new_ids and b not in new_ids) or (min(a,b),max(a,b)) in pairs:
                continue
            mark = next((r["id"] for r in rooms_by_floor[floor] if dz and
                         z <= r["door"][1] < nodes[b]["p"][1] and
                         abs(x-r["door"][0]) < DOOR_WIDTH/2), None)
            result.append([a,b,CELL,"door","DOOR_"+mark] if mark else [a,b,CELL,"walk"])

    exits = {k:remap[v] for k,v in graph["exits"].items()}
    adjacency = [[] for _ in nodes]
    for a,b,*_ in result:
        adjacency[a].append(b)
        adjacency[b].append(a)
    reachable = set(exits.values())
    pending = list(reachable)
    while pending:
        for b in adjacency[pending.pop()]:
            if b not in reachable:
                reachable.add(b)
                pending.append(b)

    anchors = {k:remap[v] for k,v in graph["rooms"].items() if v in remap}
    for r in lower:
        f = r["floor"]
        a,b,c,d,*_ = r["bounds_m"]
        x,z,_ = r["door"]
        floor_ids = [i for i in reachable if nodes[i]["floor"] == f and nodes[i]["kind"]=="floor"
                     and a+0.38 < nodes[i]["p"][0] < b-0.38 and c+0.38 < nodes[i]["p"][1] < d-0.38]
        assert len(floor_ids)>90 and max(abs(nodes[i]["p"][1]-z) for i in floor_ids)>5, r["id"]
        assert any(e[3]=="door" and e[4]=="DOOR_"+r["id"] for e in result), r["id"]
        anchors[r["id"]] = min(floor_ids,key=lambda i: math.hypot(nodes[i]["p"][0]-x,nodes[i]["p"][1]-z-r["side"]*1.0))
    graph.update(nodes=nodes,edges=result,exits=exits,rooms=anchors)

    obj = MODEL.read_bytes().split(MARKER,1)[0]
    count = obj.count(b"\nv ")
    uv_count = obj.count(b"\nvt ")
    lines = []
    for (floor,material), boxes in sorted(meshes.items()):
        lines += [f"o {PREFIX}P{floor}_{material}", "usemtl "+material, "s off"]
        for box in boxes:
            count, uv_count = add_obj_box(lines,count,uv_count,box)
    MODEL.write_bytes(obj + MARKER + ("\n".join(lines)+"\n").encode("ascii"))
    write("rooms",rooms)
    write("doors",doors)
    write("wall_colliders",walls)
    write("navigation_graph",graph,compact=True)
    print(f"{len(lower)} ambientes, {sum(r['type']=='physics_lab' for r in lower)} laboratorios, "
          f"{len(door_ids)} puertas, {len(nodes)} celdas, {len(result)} aristas.")


if __name__ == "__main__":
    main()

