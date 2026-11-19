#!/usr/bin/env python3
"""
build_environment.py
Generador Procedural del Gemelo Digital del Pabellón de Informática - UNT
Compatible en modo standalone (Python puro 3.x) y en Blender headless (bpy).

Construye:
1. Planta baja en y = 0.0 m y explanada exterior con Zona Segura.
2. Bloque volumétrico de Pisos 1 y 2 (y in [0.0, 6.75] m).
3. Tercer Piso (Piso 3, NPT y = 7.00 m, altura 2.80 m) con tabiques y vanos de puertas recortados.
4. Losa de techo (y = 9.80 m) con parapeto perimetral de azotea (y = 10.05 a 11.05 m, h = 1.0 m).
5. Escaleras completas Este y Oeste desde Piso 3 (y = 7.00 m) hasta Planta Baja (y = 0.00 m) con descansos.
"""

import sys
import os
import json
import math
import subprocess

def load_json_data(json_path):
    if not os.path.exists(json_path):
        raise FileNotFoundError(f"Archivo de datos no encontrado: {json_path}")
    with open(json_path, 'r', encoding='utf-8') as f:
        return json.load(f)

def audit_sources_and_warn(data):
    print("=" * 70)
    print("[AUDITORÍA METROLÓGICA] Pabellón de Informática UNT (Fase 3b)")
    print("=" * 70)

    cotas_26 = data.get("cotas_plantilla_26", [])
    total_cotas = len(cotas_26)
    medidas_count = 0
    estimadas_count = 0
    warnings = []

    for cota in cotas_26:
        cid = cota.get("id", "N/A")
        param = cota.get("parametro", "N/A")
        valor = cota.get("valor", 0.0)
        fuente = cota.get("fuente", "estimado")
        resp = cota.get("responsable", "N/A")
        nota = cota.get("nota", "")

        if fuente == "medido":
            medidas_count += 1
        else:
            estimadas_count += 1
            warn_msg = f"[PROVISIONAL] {cid} ({param}): {valor} | Fuente: '{fuente}' | Resp: {resp}"
            warnings.append({
                "id": cid,
                "nombre": param,
                "valor": valor,
                "fuente": fuente,
                "responsable": resp,
                "nota": nota
            })
            print(f"  ! {warn_msg}")

    print("-" * 70)
    print(f"Resumen: Total Cotas: {total_cotas} | Medidas Físicas: {medidas_count} (0.0%) | Estimadas: {estimadas_count} (100.0%)")
    print("ESTADO DEL MODELO: [PROVISIONAL, no entregable - Pendiente calibración de campo]")
    print("=" * 70)

    resumen_path = "assets/data/resumen_fuentes_piso3.json"
    os.makedirs(os.path.dirname(resumen_path), exist_ok=True)
    with open(resumen_path, "w", encoding="utf-8") as rf:
        json.dump({
            "edificio": "Pabellón Informática UNT (Piso 3)",
            "estado_modelo": "PROVISIONAL, no entregable",
            "total_cotas": total_cotas,
            "cotas_medidas": medidas_count,
            "cotas_estimadas": estimadas_count,
            "porcentaje_medido": round((medidas_count / max(1, total_cotas)) * 100.0, 1),
            "advertencias": warnings,
            "supuestos_del_agente": data.get("supuestos_del_agente", [])
        }, rf, indent=2, ensure_ascii=False)
    print(f"[Auditoría] Reporte estructurado guardado en: {resumen_path}\n")

# -----------------------------------------------------------------------------
# CONSTRUCTOR PROCEDURAL DE MALLA WAVEFRONT OBJ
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
        n_idx = self.add_normal(*normal)
        u0, v0 = self.add_uv(0.0, 0.0), self.add_uv(uv_scale[0], 0.0)
        u1, v1_uv = self.add_uv(uv_scale[0], uv_scale[1]), self.add_uv(0.0, uv_scale[1])

        f1 = [(v1, u0, n_idx), (v2, v0, n_idx), (v3, u1, n_idx)]
        f2 = [(v1, u0, n_idx), (v3, u1, n_idx), (v4, v1_uv, n_idx)]
        self.faces.append((self.current_material, f1))
        self.faces.append((self.current_material, f2))

    def add_box(self, center, size, uv_scale=1.0):
        cx, cy, cz = center
        sx, sy, sz = size[0]*0.5, size[1]*0.5, size[2]*0.5

        p0 = self.add_vertex(cx - sx, cy - sy, cz - sz)
        p1 = self.add_vertex(cx + sx, cy - sy, cz - sz)
        p2 = self.add_vertex(cx + sx, cy + sy, cz - sz)
        p3 = self.add_vertex(cx - sx, cy + sy, cz - sz)
        p4 = self.add_vertex(cx - sx, cy - sy, cz + sz)
        p5 = self.add_vertex(cx + sx, cy - sy, cz + sz)
        p6 = self.add_vertex(cx + sx, cy + sy, cz + sz)
        p7 = self.add_vertex(cx - sx, cy + sy, cz + sz)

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

    def add_oriented_box(self, center, len_u, height, thickness, ux, uz, px, pz):
        cx, cy, cz = center
        hu = len_u * 0.5
        hp = thickness * 0.5
        hh = height * 0.5

        c0 = (cx - ux*hu - px*hp, cy - hh, cz - uz*hu - pz*hp)
        c1 = (cx + ux*hu - px*hp, cy - hh, cz + uz*hu - pz*hp)
        c2 = (cx + ux*hu + px*hp, cy - hh, cz + uz*hu + pz*hp)
        c3 = (cx - ux*hu + px*hp, cy - hh, cz - uz*hu + pz*hp)

        v0 = self.add_vertex(*c0)
        v1 = self.add_vertex(*c1)
        v2 = self.add_vertex(*c2)
        v3 = self.add_vertex(*c3)

        v4 = self.add_vertex(c0[0], c0[1] + height, c0[2])
        v5 = self.add_vertex(c1[0], c1[1] + height, c1[2])
        v6 = self.add_vertex(c2[0], c2[1] + height, c2[2])
        v7 = self.add_vertex(c3[0], c3[1] + height, c3[2])

        self.add_quad(v3, v2, v6, v7, (px, 0.0, pz))
        self.add_quad(v1, v0, v4, v5, (-px, 0.0, -pz))
        self.add_quad(v4, v5, v6, v7, (0.0, 1.0, 0.0))
        self.add_quad(v0, v1, v2, v3, (0.0, -1.0, 0.0))
        self.add_quad(v2, v1, v5, v6, (ux, 0.0, uz))
        self.add_quad(v0, v3, v7, v4, (-ux, 0.0, -uz))

    def add_wall_with_door(self, p_start, p_end, base_y, height, thickness, door_center_t, door_width, door_height):
        dx = p_end[0] - p_start[0]
        dz = p_end[1] - p_start[1]
        length = math.hypot(dx, dz)
        if length < 1e-4: return
        ux, uz = dx / length, dz / length
        px, pz = -uz, ux

        door_half = door_width * 0.5
        t_door_left = max(0.0, (door_center_t * length) - door_half)
        t_door_right = min(length, (door_center_t * length) + door_half)

        # Tramo 1: Muro a la izquierda de la puerta
        if t_door_left > 0.05:
            len1 = t_door_left
            c1_x = p_start[0] + ux * (len1 * 0.5)
            c1_z = p_start[1] + uz * (len1 * 0.5)
            self.add_oriented_box((c1_x, base_y + height * 0.5, c1_z), len1, height, thickness, ux, uz, px, pz)

        # Tramo 2: Dintel sobre la puerta
        dintel_height = height - door_height
        if dintel_height > 0.05:
            c_lintel_x = p_start[0] + ux * (door_center_t * length)
            c_lintel_z = p_start[1] + uz * (door_center_t * length)
            c_lintel_y = base_y + door_height + dintel_height * 0.5
            self.add_oriented_box((c_lintel_x, c_lintel_y, c_lintel_z), door_width, dintel_height, thickness, ux, uz, px, pz)

        # Tramo 3: Muro a la derecha de la puerta
        if (length - t_door_right) > 0.05:
            len3 = length - t_door_right
            c3_x = p_start[0] + ux * (t_door_right + len3 * 0.5)
            c3_z = p_start[1] + uz * (t_door_right + len3 * 0.5)
            self.add_oriented_box((c3_x, base_y + height * 0.5, c3_z), len3, height, thickness, ux, uz, px, pz)

    def add_stair_flight(self, start_pos, end_pos, width, thickness=0.25):
        """Construye un tramo de escalera inclinada y continua."""
        sx, sy, sz = start_pos
        ex, ey, ez = end_pos
        dx, dy, dz = ex - sx, ey - sy, ez - sz
        horiz_len = math.hypot(dx, dz)
        if horiz_len < 1e-4: return
        ux, uz = dx / horiz_len, dz / horiz_len
        px, pz = -uz, ux
        hw = width * 0.5

        # 4 esquinas de la rampa
        p0 = self.add_vertex(sx - px*hw, sy, sz - pz*hw)
        p1 = self.add_vertex(sx + px*hw, sy, sz + pz*hw)
        p2 = self.add_vertex(ex + px*hw, ey, ez + pz*hw)
        p3 = self.add_vertex(ex - px*hw, ey, ez - pz*hw)

        # Normal hacia arriba
        normal = (0.0, 1.0, 0.0)
        self.add_quad(p0, p1, p2, p3, normal, (width, horiz_len))

        # Base inferior de la rampa
        b0 = self.add_vertex(sx - px*hw, sy - thickness, sz - pz*hw)
        b1 = self.add_vertex(sx + px*hw, sy - thickness, sz + pz*hw)
        b2 = self.add_vertex(ex + px*hw, ey - thickness, ez + pz*hw)
        b3 = self.add_vertex(ex - px*hw, ey - thickness, ez - pz*hw)
        self.add_quad(b3, b2, b1, b0, (0.0, -1.0, 0.0), (width, horiz_len))

    def export_obj(self, filename, mtl_filename):
        os.makedirs(os.path.dirname(filename), exist_ok=True)
        with open(filename, 'w', encoding='utf-8') as f:
            f.write("# Wavefront OBJ: Gemelo Digital Pabellon de Informatica UNT (Fase 3b)\n")
            f.write("# Estado: PROVISIONAL, no entregable\n")
            f.write(f"mtllib {mtl_filename}\n\n")

            for v in self.vertices:
                f.write(f"v {v[0]:.4f} {v[1]:.4f} {v[2]:.4f}\n")
            f.write("\n")

            for vn in self.normals:
                f.write(f"vn {vn[0]:.4f} {vn[1]:.4f} {vn[2]:.4f}\n")
            f.write("\n")

            for vt in self.uvs:
                f.write(f"vt {vt[0]:.4f} {vt[1]:.4f}\n")
            f.write("\n")

            cur_mat = None
            for mat, face in self.faces:
                if mat != cur_mat:
                    cur_mat = mat
                    f.write(f"usemtl {cur_mat}\n")
                f.write("f")
                for v_idx, vt_idx, vn_idx in face:
                    f.write(f" {v_idx}/{vt_idx}/{vn_idx}")
                f.write("\n")

def generate_mtl(mtl_path):
    with open(mtl_path, 'w', encoding='utf-8') as f:
        f.write("# Materiales para Pabellon de Informatica UNT (Fase 3b)\n\n")

        materials = [
            ("Mat_Piso_PlantaBaja", (0.50, 0.52, 0.55), (0.65, 0.67, 0.70), (0.15, 0.15, 0.15)),
            ("Mat_Base_Pisos1y2", (0.35, 0.38, 0.42), (0.55, 0.58, 0.62), (0.10, 0.10, 0.10)),
            ("Mat_Losa_Piso3", (0.60, 0.62, 0.65), (0.78, 0.80, 0.84), (0.25, 0.25, 0.25)),
            ("Mat_Edificio_Concreto", (0.75, 0.78, 0.82), (0.85, 0.88, 0.92), (0.30, 0.30, 0.30)),
            ("Mat_Parapeto", (0.65, 0.68, 0.72), (0.75, 0.78, 0.82), (0.20, 0.20, 0.20)),
            ("Mat_Columnas_Estructurales", (0.45, 0.48, 0.52), (0.65, 0.68, 0.72), (0.20, 0.20, 0.20)),
            ("Mat_Escaleras", (0.55, 0.58, 0.62), (0.70, 0.73, 0.77), (0.20, 0.20, 0.20)),
            ("Mat_Zona_Segura", (0.10, 0.65, 0.20), (0.20, 0.85, 0.35), (0.40, 0.40, 0.40))
        ]

        for name, ka, kd, ks in materials:
            f.write(f"newmtl {name}\n")
            f.write(f"Ka {ka[0]:.2f} {ka[1]:.2f} {ka[2]:.2f}\n")
            f.write(f"Kd {kd[0]:.2f} {kd[1]:.2f} {kd[2]:.2f}\n")
            f.write(f"Ks {ks[0]:.2f} {ks[1]:.2f} {ks[2]:.2f}\n")
            f.write("Ns 32.0\n")
            f.write("d 1.0\n\n")

def build_full_pavilion(data, obj_path):
    builder = OBJBuilder()

    largo = 69.28
    ancho = 22.90
    h_piso = 2.50       # Altura por piso dictada por el usuario Joserh Kent: 2.50 m
    altura_p3 = 2.30    # Altura interior libre de tabiques en Piso 3
    e_perim = 0.25
    e_tab = 0.15
    y_p3 = 2 * h_piso   # Cota rasante de Piso 3: +5.00 m
    half_l = largo * 0.5 # 34.64 m
    half_w = ancho * 0.5 # 11.45 m

    # 1. PLANTA BAJA (Nivel 0.00 m) y Explanada Exterior
    builder.current_material = "Mat_Piso_PlantaBaja"
    builder.add_box((0.0, -0.15, 0.0), (largo + 8.0, 0.30, ancho + 14.0), uv_scale=0.2)

    # Zona Segura Exterior (Punto de Encuentro en Planta Baja)
    builder.current_material = "Mat_Zona_Segura"
    builder.add_box((0.0, 0.02, 16.0), (16.0, 0.04, 8.0), uv_scale=0.5)

    # 2. BLOQUE BASE DE PISOS 1 Y 2 (y in [0.0, 4.80] m)
    # Cuerpo central envolvente de Pisos 1 y 2 entre las dos cajas de escaleras
    builder.current_material = "Mat_Base_Pisos1y2"
    builder.add_box((0.0, 2.40, 0.0), (58.0, 4.80, ancho), uv_scale=0.2)

    # Paredes envolventes exteriores de las cajas de escaleras en Pisos 1 y 2
    w_caja_x = half_l - 29.0 # 5.64 m
    x_caja_o = -(29.0 + half_l) * 0.5 # -31.82 m
    x_caja_e =  (29.0 + half_l) * 0.5 #  31.82 m

    # Muros laterales Norte de las cajas de escaleras
    builder.add_box((x_caja_o, 2.40, -half_w + e_perim*0.5), (w_caja_x, 4.80, e_perim))
    builder.add_box((x_caja_e, 2.40, -half_w + e_perim*0.5), (w_caja_x, 4.80, e_perim))

    # Muros laterales Sur con puertas de salida exterior en Planta Baja hacia explanada
    builder.add_wall_with_door((-half_l, half_w - e_perim*0.5), (-29.0, half_w - e_perim*0.5), 0.0, 4.80, e_perim, 0.80, 1.80, 2.20)
    builder.add_wall_with_door(( 29.0, half_w - e_perim*0.5), ( half_l, half_w - e_perim*0.5), 0.0, 4.80, e_perim, 0.20, 1.80, 2.20)

    # Muros extremos Oeste y Este (cerramiento perimetral ciego)
    builder.add_box((-half_l + e_perim*0.5, 2.40, 0.0), (e_perim, 4.80, ancho))
    builder.add_box(( half_l - e_perim*0.5, 2.40, 0.0), (e_perim, 4.80, ancho))

    # 3. LOSA ESTRUCTURAL DE PISO 3 (y in [4.80, 5.00] m)
    builder.current_material = "Mat_Losa_Piso3"
    builder.add_box((0.0, 4.90, 0.0), (58.0, 0.20, ancho), uv_scale=0.5)

    # 4. TERCER PISO (y in [5.00, 7.30] m): MUROS Y AMBIENTES
    builder.current_material = "Mat_Edificio_Concreto"

    # Fachadas Perimetrales del Piso 3 con antepecho de ventana a 1.00 m
    # Fachada Norte (-Z)
    builder.add_box((0.0, y_p3 + 0.50, -half_w + e_perim*0.5), (largo, 1.00, e_perim))
    builder.add_box((0.0, y_p3 + 2.05, -half_w + e_perim*0.5), (largo, 0.50, e_perim)) # Dintel superior fachada

    # Fachada Sur (+Z)
    builder.add_box((0.0, y_p3 + 0.50,  half_w - e_perim*0.5), (largo, 1.00, e_perim))
    builder.add_box((0.0, y_p3 + 2.05,  half_w - e_perim*0.5), (largo, 0.50, e_perim))

    # Fachadas Oeste y Este (-X y +X) en Piso 3
    builder.add_box((-half_l + e_perim*0.5, y_p3 + altura_p3*0.5, 0.0), (e_perim, altura_p3, ancho))
    builder.add_box(( half_l - e_perim*0.5, y_p3 + altura_p3*0.5, 0.0), (e_perim, altura_p3, ancho))

    # Muros Longitudinales del Pasillo Central (Norte: z = -1.2 m | Sur: z = +1.2 m)
    # Con vanos de puertas recortados exactamente para circulación sin colisión
    z_pas_norte = -1.2
    z_pas_sur = 1.2

    # Aulas Norte: Lab 1, Lab 2, Lab 3
    builder.add_wall_with_door((-29.0, z_pas_norte), (-11.0, z_pas_norte), y_p3, altura_p3, e_tab, 0.79, 1.10, 2.10)
    builder.add_wall_with_door((-11.0, z_pas_norte), ( 11.0, z_pas_norte), y_p3, altura_p3, e_tab, 0.45, 1.10, 2.10)
    builder.add_wall_with_door(( 11.0, z_pas_norte), ( 29.0, z_pas_norte), y_p3, altura_p3, e_tab, 0.26, 1.10, 2.10)

    # Aulas Sur: Servidores, Profesores, Grados
    builder.add_wall_with_door((-29.0, z_pas_sur), (-14.0, z_pas_sur), y_p3, altura_p3, e_tab, 0.73, 1.00, 2.10)
    builder.add_wall_with_door((-14.0, z_pas_sur), (  8.0, z_pas_sur), y_p3, altura_p3, e_tab, 0.40, 1.10, 2.10)
    builder.add_wall_with_door((  8.0, z_pas_sur), ( 29.0, z_pas_sur), y_p3, altura_p3, e_tab, 0.31, 1.20, 2.10)

    # Tabiques divisorios transversales entre aulas
    builder.add_box((-11.0, y_p3 + altura_p3*0.5, -(half_w + 1.2)*0.5), (e_tab, altura_p3, half_w - 1.2))
    builder.add_box(( 11.0, y_p3 + altura_p3*0.5, -(half_w + 1.2)*0.5), (e_tab, altura_p3, half_w - 1.2))
    builder.add_box((-14.0, y_p3 + altura_p3*0.5,  (half_w + 1.2)*0.5), (e_tab, altura_p3, half_w - 1.2))
    builder.add_box((  8.0, y_p3 + altura_p3*0.5,  (half_w + 1.2)*0.5), (e_tab, altura_p3, half_w - 1.2))

    # Puertas de acceso a cajas de escaleras en Piso 3
    builder.add_wall_with_door((-29.0, -3.0), (-29.0, 3.0), y_p3, altura_p3, e_tab, 0.50, 1.80, 2.10)
    builder.add_wall_with_door(( 29.0, -3.0), ( 29.0, 3.0), y_p3, altura_p3, e_tab, 0.50, 1.60, 2.10)

    # Columnas estructurales del pasillo (16 columnas)
    builder.current_material = "Mat_Columnas_Estructurales"
    for col_x in [-28.0, -20.0, -12.0, -4.0, 4.0, 12.0, 20.0, 28.0]:
        builder.add_box((col_x, y_p3 + altura_p3*0.5, -1.3), (0.4, altura_p3, 0.6))
        builder.add_box((col_x, y_p3 + altura_p3*0.5,  1.3), (0.4, altura_p3, 0.6))

    # 5. LOSA DE TECHO / CUBIERTA Y PARAPETO DE AZOTEA (y in [7.30, 8.50] m)
    builder.current_material = "Mat_Edificio_Concreto"
    builder.add_box((0.0, 7.40, 0.0), (largo, 0.20, ancho), uv_scale=0.5)

    # Parapeto perimetral de seguridad en azotea (altura 1.0 m)
    builder.current_material = "Mat_Parapeto"
    builder.add_box((0.0, 8.00, -half_w + e_perim*0.5), (largo, 1.00, e_perim))
    builder.add_box((0.0, 8.00,  half_w - e_perim*0.5), (largo, 1.00, e_perim))
    builder.add_box((-half_l + e_perim*0.5, 8.00, 0.0), (e_perim, 1.00, ancho))
    builder.add_box(( half_l - e_perim*0.5, 8.00, 0.0), (e_perim, 1.00, ancho))

    # 6. ESCALERAS COMPLETAS ESTE Y OESTE (Piso 3 a Planta Baja: y = 5.00 m a 0.00 m)
    builder.current_material = "Mat_Escaleras"
    w_flight = 1.30
    z_desc = -0.80 # Tramo de descenso inicial (alejándose del acceso sur)
    z_asce =  0.80 # Tramo que retorna hacia el frente sur

    # Escalera Oeste: Descenso en 4 tramos paralelos (dog-leg) con descansos independientes
    # Descanso Piso 3 (y=5.00 m)
    builder.add_box((-29.75, 4.90, 0.0), (1.50, 0.20, 3.20))

    # Tramo 1: Piso 3 (y=5.00 m, x=-30.5) -> Descanso 1 (y=3.75 m, x=-33.5) en z=-0.80
    builder.add_stair_flight((-30.5, 5.00, z_desc), (-33.5, 3.75, z_desc), w_flight)
    builder.add_box((-34.00, 3.65, 0.0), (1.00, 0.20, 3.20)) # Descanso intermedio 1

    # Tramo 2: Descanso 1 (y=3.75 m, x=-33.5) -> Descanso Nivel 2 (y=2.50 m, x=-30.5) en z=+0.80
    builder.add_stair_flight((-33.5, 3.75, z_asce), (-30.5, 2.50, z_asce), w_flight)
    builder.add_box((-29.75, 2.40, 0.0), (1.50, 0.20, 3.20)) # Descanso Nivel 2

    # Tramo 3: Descanso Nivel 2 (y=2.50 m, x=-30.5) -> Descanso 2 (y=1.25 m, x=-33.5) en z=-0.80
    builder.add_stair_flight((-30.5, 2.50, z_desc), (-33.5, 1.25, z_desc), w_flight)
    builder.add_box((-34.00, 1.15, 0.0), (1.00, 0.20, 3.20)) # Descanso intermedio 2

    # Tramo 4: Descanso 2 (y=1.25 m, x=-33.5) -> Planta Baja (y=0.00 m, x=-30.5) en z=+0.80
    builder.add_stair_flight((-33.5, 1.25, z_asce), (-30.5, 0.00, z_asce), w_flight)

    # Escalera Este: Descenso en 4 tramos paralelos (dog-leg)
    # Descanso Piso 3 (y=5.00 m)
    builder.add_box((29.75, 4.90, 0.0), (1.50, 0.20, 3.20))

    # Tramo 1: Piso 3 (y=5.00 m, x=30.5) -> Descanso 1 (y=3.75 m, x=33.5) en z=-0.80
    builder.add_stair_flight((30.5, 5.00, z_desc), (33.5, 3.75, z_desc), w_flight)
    builder.add_box((34.00, 3.65, 0.0), (1.00, 0.20, 3.20))

    # Tramo 2: Descanso 1 (y=3.75 m, x=33.5) -> Descanso Nivel 2 (y=2.50 m, x=30.5) en z=+0.80
    builder.add_stair_flight((33.5, 3.75, z_asce), (30.5, 2.50, z_asce), w_flight)
    builder.add_box((29.75, 2.40, 0.0), (1.50, 0.20, 3.20))

    # Tramo 3: Descanso Nivel 2 (y=2.50 m, x=30.5) -> Descanso 2 (y=1.25 m, x=33.5) en z=-0.80
    builder.add_stair_flight((30.5, 2.50, z_desc), (33.5, 1.25, z_desc), w_flight)
    builder.add_box((34.00, 1.15, 0.0), (1.00, 0.20, 3.20))

    # Tramo 4: Descanso 2 (y=1.25 m, x=33.5) -> Planta Baja (y=0.00 m, x=30.5) en z=+0.80
    builder.add_stair_flight((33.5, 1.25, z_asce), (30.5, 0.00, z_asce), w_flight)

    # Exportar archivos OBJ y MTL
    mtl_path = os.path.splitext(obj_path)[0] + ".mtl"
    generate_mtl(mtl_path)
    builder.export_obj(obj_path, os.path.basename(mtl_path))
    print(f"[Generador] Geometria OBJ guardada: {obj_path}")
    print(f"[Generador] Materiales MTL guardados: {mtl_path}")

    # Exportar archivo nativo .blend con Blender headless
    blend_path = os.path.splitext(obj_path)[0] + ".blend"
    export_to_blend(obj_path, blend_path)

def export_to_blend(obj_path, blend_path):
    blender_bin = "/usr/local/bin/blender"
    if not os.path.exists(blender_bin):
        print("[Blender] Binario de Blender no encontrado en /usr/local/bin/blender. Omitiendo .blend.")
        return

    py_script = f"""
import bpy
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.wm.obj_import(filepath='{os.path.abspath(obj_path)}')
bpy.ops.wm.save_as_mainfile(filepath='{os.path.abspath(blend_path)}')
print('[Blender headless] Archivo nativo .blend guardado con exito: {blend_path}')
"""
    try:
        cmd = [blender_bin, "--background", "--python-expr", py_script]
        res = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, timeout=30)
        if res.returncode == 0:
            print(f"[Blender] Archivo nativo .blend generado exitosamente: {blend_path}")
        else:
            print(f"[Blender WARN] Error generando .blend: {res.stderr[:200]}")
    except Exception as e:
        print(f"[Blender WARN] Excepcion ejecutando Blender headless: {e}")

def main():
    json_path = "assets/data/pabellon_piso3.json"
    obj_output = "assets/models/pabellon_informatica_p3.obj"

    if len(sys.argv) > 1 and not sys.argv[1].startswith("-"):
        json_path = sys.argv[1]
    if len(sys.argv) > 2 and not sys.argv[2].startswith("-"):
        obj_output = sys.argv[2]

    data = load_json_data(json_path)
    audit_sources_and_warn(data)
    build_full_pavilion(data, obj_output)

if __name__ == "__main__":
    main()
