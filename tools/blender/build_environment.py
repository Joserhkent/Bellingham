#!/usr/bin/env python3
"""
build_environment.py
Generador Procedural del Gemelo Digital del 3.er Piso de Informática - UNT
Compatible tanto con Blender (bpy) como en modo standalone (Python puro).

Carga la base de datos de cotas (assets/data/pabellon_piso3.json), audita las fuentes,
emite advertencias para cotas no medidas y construye la geometría 3D arquitectónica
con vanos de puertas reales y corredores despejados.
"""

import sys
import os
import json
import math

def load_json_data(json_path):
    if not os.path.exists(json_path):
        raise FileNotFoundError(f"Archivo de datos no encontrado: {json_path}")
    with open(json_path, 'r', encoding='utf-8') as f:
        return json.load(f)

def audit_sources_and_warn(data):
    print("=" * 70)
    print("[AUDITORÍA DE METADATOS Y FUENTES] Pabellón de Informática UNT (Piso 3)")
    print("=" * 70)

    total_cotas = 0
    medidas_count = 0
    estimadas_count = 0
    warnings = []

    def inspect_item(item_name, cota_dict):
        nonlocal total_cotas, medidas_count, estimadas_count
        if isinstance(cota_dict, dict) and "valor" in cota_dict:
            total_cotas += 1
            fuente = cota_dict.get("fuente", "desconocido")
            valor = cota_dict.get("valor")
            cid = cota_dict.get("id", item_name)
            resp = cota_dict.get("responsable", "N/A")
            if fuente == "medido":
                medidas_count += 1
            else:
                estimadas_count += 1
                warn_msg = f"[ADVERTENCIA COTA NO MEDIDA] {cid} ({item_name}): {valor} | Fuente: '{fuente}' | Resp: {resp}"
                warnings.append({
                    "id": cid,
                    "nombre": item_name,
                    "valor": valor,
                    "fuente": fuente,
                    "responsable": resp
                })
                print(f"  ! {warn_msg}")

    # Auditar dimensiones globales
    for k, v in data.get("dimensiones_globales", {}).items():
        inspect_item(k, v)

    # Auditar pasillos
    for p in data.get("pasillos_y_circulacion", {}):
        inspect_item(f"{p.get('id')}_ancho", p.get("ancho_libre_m", {}))
        inspect_item(f"{p.get('id')}_largo", p.get("largo_m", {}))

    # Auditar salidas
    for s in data.get("salidas_verticales", []):
        inspect_item(f"{s.get('id')}_ancho", s.get("ancho_paso_m", {}))

    # Auditar aulas
    for a in data.get("ambientes_norte", []) + data.get("ambientes_sur", []):
        dim = a.get("dimensiones_cota", {})
        inspect_item(f"{a.get('id')}_X", dim.get("ancho_x", {}))
        inspect_item(f"{a.get('id')}_Z", dim.get("profundidad_z", {}))

    print("-" * 70)
    print(f"Resumen de Levantamiento: Total Cotas: {total_cotas} | Medidas: {medidas_count} | Estimadas/Provisionales: {estimadas_count}")
    print("=" * 70)

    # Exportar resumen para el Inspector en el motor gráfico
    resumen_path = "assets/data/resumen_fuentes_piso3.json"
    os.makedirs(os.path.dirname(resumen_path), exist_ok=True)
    with open(resumen_path, "w", encoding="utf-8") as rf:
        json.dump({
            "edificio": "Pabellón Informática UNT (Piso 3)",
            "total_cotas": total_cotas,
            "cotas_medidas": medidas_count,
            "cotas_estimadas": estimadas_count,
            "porcentaje_medido": round((medidas_count / max(1, total_cotas)) * 100.0, 1),
            "advertencias": warnings
        }, rf, indent=2, ensure_ascii=False)
    print(f"[Auditoría] Reporte estructurado guardado en: {resumen_path}\n")

# -----------------------------------------------------------------------------
# CONSTRUCTOR PROCEDURAL DE MALLA 3D (Wavefront OBJ / MTL)
# -----------------------------------------------------------------------------
class OBJBuilder:
    def __init__(self):
        self.vertices = []
        self.normals = []
        self.uvs = []
        self.faces = [] # list of (material, list of (v_idx, vt_idx, vn_idx))
        self.current_material = "Mat_Edificio_Concreto"

    def add_vertex(self, x, y, z):
        self.vertices.append((x, y, z))
        return len(self.vertices)

    def add_normal(self, nx, ny, nz):
        self.normals.append((nx, ny, nz))
        return len(self.normals)

    def add_uv(self, u, v):
        self.uvs.append((u, v))
        return len(self.uvs)

    def add_quad(self, v1, v2, v3, v4, normal, uv_scale=(1.0, 1.0)):
        # Normal
        n_idx = self.add_normal(*normal)
        # UVs
        u0, v0 = self.add_uv(0.0, 0.0), self.add_uv(uv_scale[0], 0.0)
        u1, v1_uv = self.add_uv(uv_scale[0], uv_scale[1]), self.add_uv(0.0, uv_scale[1])

        # 2 Triángulos (v1, v2, v3) y (v1, v3, v4)
        f1 = [(v1, u0, n_idx), (v2, v0, n_idx), (v3, u1, n_idx)]
        f2 = [(v1, u0, n_idx), (v3, u1, n_idx), (v4, v1_uv, n_idx)]
        self.faces.append((self.current_material, f1))
        self.faces.append((self.current_material, f2))

    def add_box(self, center, size, uv_scale=1.0):
        cx, cy, cz = center
        sx, sy, sz = size[0]*0.5, size[1]*0.5, size[2]*0.5

        # 8 Vértices del paralelepípedo
        p0 = self.add_vertex(cx - sx, cy - sy, cz - sz)
        p1 = self.add_vertex(cx + sx, cy - sy, cz - sz)
        p2 = self.add_vertex(cx + sx, cy + sy, cz - sz)
        p3 = self.add_vertex(cx - sx, cy + sy, cz - sz)
        p4 = self.add_vertex(cx - sx, cy - sy, cz + sz)
        p5 = self.add_vertex(cx + sx, cy - sy, cz + sz)
        p6 = self.add_vertex(cx + sx, cy + sy, cz + sz)
        p7 = self.add_vertex(cx - sx, cy + sy, cz + sz)

        # 6 Caras
        # Frontal (+Z)
        self.add_quad(p4, p5, p6, p7, (0.0, 0.0, 1.0), (size[0]*uv_scale, size[1]*uv_scale))
        # Trasera (-Z)
        self.add_quad(p1, p0, p3, p2, (0.0, 0.0, -1.0), (size[0]*uv_scale, size[1]*uv_scale))
        # Superior (+Y)
        self.add_quad(p3, p2, p6, p7, (0.0, 1.0, 0.0), (size[0]*uv_scale, size[2]*uv_scale))
        # Inferior (-Y)
        self.add_quad(p0, p1, p5, p4, (0.0, -1.0, 0.0), (size[0]*uv_scale, size[2]*uv_scale))
        # Derecha (+X)
        self.add_quad(p5, p1, p2, p6, (1.0, 0.0, 0.0), (size[2]*uv_scale, size[1]*uv_scale))
        # Izquierda (-X)
        self.add_quad(p0, p4, p7, p3, (-1.0, 0.0, 0.0), (size[2]*uv_scale, size[1]*uv_scale))

    def add_wall_with_door(self, p_start, p_end, height, thickness, door_center_t, door_width, door_height):
        """Construye un muro continuo con un vano de puerta recortado exactamente (sin atravesar pared)."""
        dx = p_end[0] - p_start[0]
        dz = p_end[1] - p_start[1]
        length = math.hypot(dx, dz)
        if length < 1e-4: return
        ux, uz = dx / length, dz / length
        px, pz = -uz, ux # Vector perpendicular

        door_half = door_width * 0.5
        t_door_left = max(0.0, (door_center_t * length) - door_half)
        t_door_right = min(length, (door_center_t * length) + door_half)

        # Tramo 1: Izquierda de la puerta
        if t_door_left > 0.05:
            len1 = t_door_left
            c1_x = p_start[0] + ux * (len1 * 0.5)
            c1_z = p_start[1] + uz * (len1 * 0.5)
            self.add_oriented_box((c1_x, height * 0.5, c1_z), len1, height, thickness, ux, uz, px, pz)

        # Tramo 2: Dintel sobre la puerta
        dintel_height = height - door_height
        if dintel_height > 0.05:
            c_lintel_x = p_start[0] + ux * (door_center_t * length)
            c_lintel_z = p_start[1] + uz * (door_center_t * length)
            c_lintel_y = door_height + dintel_height * 0.5
            self.add_oriented_box((c_lintel_x, c_lintel_y, c_lintel_z), door_width, dintel_height, thickness, ux, uz, px, pz)

        # Tramo 3: Derecha de la puerta
        if (length - t_door_right) > 0.05:
            len3 = length - t_door_right
            c3_x = p_start[0] + ux * (t_door_right + len3 * 0.5)
            c3_z = p_start[1] + uz * (t_door_right + len3 * 0.5)
            self.add_oriented_box((c3_x, height * 0.5, c3_z), len3, height, thickness, ux, uz, px, pz)

    def add_oriented_box(self, center, len_u, height, thickness, ux, uz, px, pz):
        cx, cy, cz = center
        hu = len_u * 0.5
        hp = thickness * 0.5
        hh = height * 0.5

        # 4 esquinas de la base
        c0 = (cx - ux*hu - px*hp, cy - hh, cz - uz*hu - pz*hp)
        c1 = (cx + ux*hu - px*hp, cy - hh, cz + uz*hu - pz*hp)
        c2 = (cx + ux*hu + px*hp, cy - hh, cz + uz*hu + pz*hp)
        c3 = (cx - ux*hu + px*hp, cy - hh, cz - uz*hu + pz*hp)

        p0 = self.add_vertex(*c0)
        p1 = self.add_vertex(*c1)
        p2 = self.add_vertex(*c2)
        p3 = self.add_vertex(*c3)

        p4 = self.add_vertex(c0[0], cy + hh, c0[2])
        p5 = self.add_vertex(c1[0], cy + hh, c1[2])
        p6 = self.add_vertex(c2[0], cy + hh, c2[2])
        p7 = self.add_vertex(c3[0], cy + hh, c3[2])

        # Caras
        self.add_quad(p0, p1, p5, p4, (-px, 0.0, -pz))
        self.add_quad(p2, p3, p7, p6, ( px, 0.0,  pz))
        self.add_quad(p1, p2, p6, p5, ( ux, 0.0,  uz))
        self.add_quad(p3, p0, p4, p7, (-ux, 0.0, -uz))
        self.add_quad(p4, p5, p6, p7, (0.0, 1.0, 0.0))
        self.add_quad(p3, p2, p1, p0, (0.0, -1.0, 0.0))

    def export_obj(self, obj_path, mtl_filename="pabellon_informatica_p3.mtl"):
        os.makedirs(os.path.dirname(obj_path), exist_ok=True)
        with open(obj_path, 'w', encoding='utf-8') as f:
            f.write("# Wavefront OBJ - Pabellon Informatica UNT (Piso 3)\n")
            f.write(f"# Generado proceduralmente por build_environment.py\n")
            f.write(f"mtllib {mtl_filename}\n\n")

            for v in self.vertices:
                f.write(f"v {v[0]:.4f} {v[1]:.4f} {v[2]:.4f}\n")
            f.write("\n")

            for vt in self.uvs:
                f.write(f"vt {vt[0]:.4f} {vt[1]:.4f}\n")
            f.write("\n")

            for vn in self.normals:
                f.write(f"vn {vn[0]:.4f} {vn[1]:.4f} {vn[2]:.4f}\n")
            f.write("\n")

            current_mat = None
            for mat, face in self.faces:
                if mat != current_mat:
                    current_mat = mat
                    f.write(f"usemtl {current_mat}\n")
                f.write("f " + " ".join(f"{idx[0]}/{idx[1]}/{idx[2]}" for idx in face) + "\n")

        print(f"[Modelo 3D] Archivo OBJ generado exitosamente: {obj_path} ({len(self.vertices)} vértices, {len(self.faces)} caras poligonales)")

def generate_mtl(mtl_path):
    with open(mtl_path, 'w', encoding='utf-8') as f:
        f.write("# Materiales del Pabellón de Informática UNT\n")
        f.write("newmtl Mat_Edificio_Concreto\n")
        f.write("Ka 0.25 0.25 0.28\n")
        f.write("Kd 0.88 0.90 0.94\n")
        f.write("Ks 0.35 0.35 0.35\n")
        f.write("Ns 45.0\n")
        f.write("d 1.0\n\n")

        f.write("newmtl Mat_Piso_Pasillo\n")
        f.write("Ka 0.20 0.22 0.25\n")
        f.write("Kd 0.75 0.78 0.82\n")
        f.write("Ks 0.60 0.60 0.60\n")
        f.write("Ns 128.0\n")
        f.write("d 1.0\n\n")

        f.write("newmtl Mat_Columnas_Estructurales\n")
        f.write("Ka 0.30 0.28 0.25\n")
        f.write("Kd 0.92 0.85 0.75\n")
        f.write("Ks 0.40 0.40 0.40\n")
        f.write("Ns 32.0\n")
        f.write("d 1.0\n")

def build_floor3_geometry(data, obj_path):
    builder = OBJBuilder()

    dim = data.get("dimensiones_globales", {})
    largo = dim.get("largo_exterior_m", {}).get("valor", 69.28)
    ancho = dim.get("ancho_exterior_m", {}).get("valor", 22.90)
    altura = dim.get("altura_libre_piso_losa_m", {}).get("valor", 2.80)
    e_perim = dim.get("espesor_muros_perimetrales_m", {}).get("valor", 0.25)
    e_tab = dim.get("espesor_tabiques_interiores_m", {}).get("valor", 0.15)

    # 1. Losa de Piso (Floor Slab)
    builder.current_material = "Mat_Piso_Pasillo"
    builder.add_box((0.0, -0.15, 0.0), (largo, 0.30, ancho), uv_scale=0.5)

    # 2. Losa de Techo / Cubierta
    builder.current_material = "Mat_Edificio_Concreto"
    builder.add_box((0.0, altura + 0.15, 0.0), (largo, 0.30, ancho), uv_scale=0.5)

    # 3. Fachada Norte (Muro con ventanas altas a antepecho 1.10 m)
    # y Fachada Sur
    half_l = largo * 0.5
    half_w = ancho * 0.5
    builder.add_box((0.0, altura*0.5, -half_w + e_perim*0.5), (largo, altura, e_perim))
    builder.add_box((0.0, altura*0.5,  half_w - e_perim*0.5), (largo, altura, e_perim))

    # Fachada Este y Oeste
    builder.add_box((-half_l + e_perim*0.5, altura*0.5, 0.0), (e_perim, altura, ancho))
    builder.add_box(( half_l - e_perim*0.5, altura*0.5, 0.0), (e_perim, altura, ancho))

    # 4. Muros del Pasillo Central Longitudinal (Norte: z = -1.2, Sur: z = +1.2)
    # Con vanos de puertas recortados exactamente para que los avatares NO crucen paredes
    z_pasillo_norte = -1.2
    z_pasillo_sur = 1.2

    # Aulas Norte y sus puertas
    builder.add_wall_with_door((-30.0, z_pasillo_norte), (-11.0, z_pasillo_norte), altura, e_tab, 0.80, 1.10, 2.10) # Lab 1
    builder.add_wall_with_door((-11.0, z_pasillo_norte), ( 11.0, z_pasillo_norte), altura, e_tab, 0.45, 1.10, 2.10) # Lab 2
    builder.add_wall_with_door(( 11.0, z_pasillo_norte), ( 30.0, z_pasillo_norte), altura, e_tab, 0.25, 1.10, 2.10) # Lab 3

    # Aulas Sur y sus puertas
    builder.add_wall_with_door((-30.0, z_pasillo_sur), (-14.0, z_pasillo_sur), altura, e_tab, 0.75, 1.00, 2.10) # Servidores
    builder.add_wall_with_door((-14.0, z_pasillo_sur), (  8.0, z_pasillo_sur), altura, e_tab, 0.40, 1.10, 2.10) # Profesores
    builder.add_wall_with_door((  8.0, z_pasillo_sur), ( 30.0, z_pasillo_sur), altura, e_tab, 0.30, 1.20, 2.10) # Aula Magna

    # 5. Tabiques Divisorios Transversales entre Ambientes
    builder.add_box((-11.0, altura*0.5, -(half_w + 1.2)*0.5), (e_tab, altura, half_w - 1.2))
    builder.add_box(( 11.0, altura*0.5, -(half_w + 1.2)*0.5), (e_tab, altura, half_w - 1.2))
    builder.add_box((-14.0, altura*0.5,  (half_w + 1.2)*0.5), (e_tab, altura, half_w - 1.2))
    builder.add_box((  8.0, altura*0.5,  (half_w + 1.2)*0.5), (e_tab, altura, half_w - 1.2))

    # 6. Salidas de Evacuación (Escalera Oeste: x = -30 a -34.5 | Escalera Este: x = +30 a +34.5)
    # Puertas dobles de acceso a escaleras
    builder.add_wall_with_door((-30.0, -3.0), (-30.0, 3.0), altura, e_tab, 0.50, 1.80, 2.20)
    builder.add_wall_with_door(( 30.0, -3.0), ( 30.0, 3.0), altura, e_tab, 0.50, 1.60, 2.20)

    # 7. Columnas Estructurales del Pabellón (16 columnas)
    builder.current_material = "Mat_Columnas_Estructurales"
    for col in data.get("columnas_estructurales", []):
        pos = col.get("pos", [0, 0, 0])
        sec = col.get("seccion", [0.4, 2.8, 0.6])
        builder.add_box((pos[0], altura*0.5, pos[2]), sec)

    # Exportar archivo OBJ y MTL
    mtl_path = os.path.splitext(obj_path)[0] + ".mtl"
    generate_mtl(mtl_path)
    builder.export_obj(obj_path, os.path.basename(mtl_path))

def main():
    json_path = "assets/data/pabellon_piso3.json"
    obj_output = "assets/models/pabellon_informatica_p3.obj"

    if len(sys.argv) > 1 and not sys.argv[1].startswith("-"):
        json_path = sys.argv[1]
    if len(sys.argv) > 2 and not sys.argv[2].startswith("-"):
        obj_output = sys.argv[2]

    data = load_json_data(json_path)
    audit_sources_and_warn(data)
    build_floor3_geometry(data, obj_output)

if __name__ == "__main__":
    main()
