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
        self.wall_colliders = []

    def record_collider(self, min_x, min_y, min_z, max_x, max_y, max_z):
        self.wall_colliders.append({
            "min": [round(min(float(min_x), float(max_x)), 3),
                    round(min(float(min_y), float(max_y)), 3),
                    round(min(float(min_z), float(max_z)), 3)],
            "max": [round(max(float(min_x), float(max_x)), 3),
                    round(max(float(min_y), float(max_y)), 3),
                    round(max(float(min_z), float(max_z)), 3)]
        })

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

    def add_box(self, center, size, uv_scale=1.0, is_collider=False):
        cx, cy, cz = center
        sx, sy, sz = size[0]*0.5, size[1]*0.5, size[2]*0.5

        if is_collider:
            self.record_collider(cx - sx, cy - sy, cz - sz, cx + sx, cy + sy, cz + sz)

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

    def add_oriented_box(self, center, len_u, height, thickness, ux, uz, px, pz, is_collider=False):
        cx, cy, cz = center
        hu = len_u * 0.5
        hp = thickness * 0.5
        hh = height * 0.5

        c0 = (cx - ux*hu - px*hp, cy - hh, cz - uz*hu - pz*hp)
        c1 = (cx + ux*hu - px*hp, cy - hh, cz + uz*hu - pz*hp)
        c2 = (cx + ux*hu + px*hp, cy - hh, cz + uz*hu + pz*hp)
        c3 = (cx - ux*hu + px*hp, cy - hh, cz - uz*hu + pz*hp)

        c4 = (c0[0], c0[1] + height, c0[2])
        c5 = (c1[0], c1[1] + height, c1[2])
        c6 = (c2[0], c2[1] + height, c2[2])
        c7 = (c3[0], c3[1] + height, c3[2])

        if is_collider:
            all_pts = [c0, c1, c2, c3, c4, c5, c6, c7]
            self.record_collider(min(p[0] for p in all_pts), min(p[1] for p in all_pts), min(p[2] for p in all_pts),
                                 max(p[0] for p in all_pts), max(p[1] for p in all_pts), max(p[2] for p in all_pts))

        v0 = self.add_vertex(*c0)
        v1 = self.add_vertex(*c1)
        v2 = self.add_vertex(*c2)
        v3 = self.add_vertex(*c3)

        v4 = self.add_vertex(*c4)
        v5 = self.add_vertex(*c5)
        v6 = self.add_vertex(*c6)
        v7 = self.add_vertex(*c7)

        self.add_quad(v3, v2, v6, v7, (px, 0.0, pz))
        self.add_quad(v1, v0, v4, v5, (-px, 0.0, -pz))
        self.add_quad(v4, v5, v6, v7, (0.0, 1.0, 0.0))
        self.add_quad(v0, v1, v2, v3, (0.0, -1.0, 0.0))
        self.add_quad(v2, v1, v5, v6, (ux, 0.0, uz))
        self.add_quad(v0, v3, v7, v4, (-ux, 0.0, -uz))

    def add_wall_with_door(self, p_start, p_end, base_y, height, thickness, door_center_t, door_width, door_height, is_collider=True):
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
            self.add_oriented_box((c1_x, base_y + height * 0.5, c1_z), len1, height, thickness, ux, uz, px, pz, is_collider=is_collider)

        # Tramo 2: Dintel sobre la puerta (la puerta misma es espacio libre)
        dintel_height = height - door_height
        if dintel_height > 0.05:
            c_lintel_x = p_start[0] + ux * (door_center_t * length)
            c_lintel_z = p_start[1] + uz * (door_center_t * length)
            c_lintel_y = base_y + door_height + dintel_height * 0.5
            self.add_oriented_box((c_lintel_x, c_lintel_y, c_lintel_z), door_width, dintel_height, thickness, ux, uz, px, pz, is_collider=False)

        # Tramo 3: Muro a la derecha de la puerta
        if (length - t_door_right) > 0.05:
            len3 = length - t_door_right
            c3_x = p_start[0] + ux * (t_door_right + len3 * 0.5)
            c3_z = p_start[1] + uz * (t_door_right + len3 * 0.5)
            self.add_oriented_box((c3_x, base_y + height * 0.5, c3_z), len3, height, thickness, ux, uz, px, pz, is_collider=is_collider)

    def add_stair_flight(self, start_pos, end_pos, width, num_steps=8):
        """Construye un tramo de escalera con peldaños 3D macizos, huella, contrahuella cerrada,
        losa rampa portante maciza inferior de 20 cm, zancas laterales de concreto,
        franja amarilla antideslizante enrasada y barandilla reglamentaria."""
        sx, sy, sz = start_pos
        ex, ey, ez = end_pos
        dx, dy, dz = ex - sx, ey - sy, ez - sz
        horiz_len = math.hypot(dx, dz)
        if horiz_len < 1e-4: return
        ux, uz = dx / horiz_len, dz / horiz_len
        px, pz = -uz, ux
        hw = width * 0.5

        step_run = horiz_len / num_steps
        step_rise = dy / num_steps

        # 1. Peldaños 3D macizos con contrahuella cerrada que penetran en la losa rampa
        for i in range(num_steps):
            frac_start = i / num_steps
            frac_end = (i + 1) / num_steps
            frac_mid = (i + 0.5) / num_steps

            bx = sx + ux * (frac_mid * horiz_len)
            bz = sz + uz * (frac_mid * horiz_len)
            step_y_top = sy + (i + 1) * step_rise
            step_height = abs(step_rise) + 0.20 # Espesor macizo que se embebe en la losa inferior

            # Peldaño de piedra oscura (huella y contrahuella macizas)
            self.current_material = "Mat_Escaleras_Peldanos"
            self.add_oriented_box((bx, step_y_top - step_height * 0.5, bz), step_run, step_height, width, ux, uz, px, pz)

            # Franja amarilla de seguridad en la arista de cada peldaño (enrasada exactamente en el borde)
            self.current_material = "Mat_Escaleras_Borde"
            edge_offset = 0.025
            edge_x = sx + ux * (frac_end * horiz_len - edge_offset)
            edge_z = sz + uz * (frac_end * horiz_len - edge_offset)
            self.add_oriented_box((edge_x, step_y_top - 0.005, edge_z), 0.05, 0.010, width - 0.02, ux, uz, px, pz)

        # 2. Losa rampa portante inferior maciza de concreto (cielo de escalera continuo)
        self.current_material = "Mat_Escaleras"
        slab_thick = 0.20
        # Cara inferior inclinada de la rampa
        p0_b = self.add_vertex(sx - px*hw, sy - abs(step_rise) - slab_thick, sz - pz*hw)
        p1_b = self.add_vertex(sx + px*hw, sy - abs(step_rise) - slab_thick, sz + pz*hw)
        p2_b = self.add_vertex(ex + px*hw, ey - slab_thick, ez + pz*hw)
        p3_b = self.add_vertex(ex - px*hw, ey - slab_thick, ez - pz*hw)
        self.add_quad(p3_b, p2_b, p1_b, p0_b, (0.0, -1.0, 0.0), (width, horiz_len))

        # Cierre vertical en el arranque superior
        p0_t = self.add_vertex(sx - px*hw, sy - abs(step_rise), sz - pz*hw)
        p1_t = self.add_vertex(sx + px*hw, sy - abs(step_rise), sz + pz*hw)
        self.add_quad(p0_b, p1_b, p1_t, p0_t, (-ux, 0.0, -uz), (width, slab_thick))

        # Cierre vertical en el desembarque inferior
        p2_t = self.add_vertex(ex + px*hw, ey, ez + pz*hw)
        p3_t = self.add_vertex(ex - px*hw, ey, ez - pz*hw)
        self.add_quad(p2_b, p3_b, p3_t, p2_t, (ux, 0.0, uz), (width, slab_thick))

        # 3. Barandilla metálica de acero inoxidable y pasamanos continuo
        self.current_material = "Mat_Barandilla"
        rail_offset = hw - 0.06
        for frac in [0.0, 0.33, 0.67, 1.0]:
            post_x = sx + ux * (frac * horiz_len) + px * rail_offset
            post_z = sz + uz * (frac * horiz_len) + pz * rail_offset
            post_y = sy + frac * dy
            self.add_box((post_x, post_y + 0.45, post_z), (0.05, 0.90, 0.05))

        # Pasamanos superior continuo (altura 0.90 m)
        c_rx = sx + ux * (horiz_len * 0.5) + px * rail_offset
        c_ry = sy + dy * 0.5 + 0.90
        c_rz = sz + uz * (horiz_len * 0.5) + pz * rail_offset
        self.add_oriented_box((c_rx, c_ry, c_rz), horiz_len, 0.06, 0.06, ux, uz, px, pz)

        # Barrote intermedio de seguridad a media altura (0.45 m)
        c_ry_mid = sy + dy * 0.5 + 0.45
        self.add_oriented_box((c_rx, c_ry_mid, c_rz), horiz_len, 0.04, 0.04, ux, uz, px, pz)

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

        json_colliders_path = "assets/data/wall_colliders.json"
        os.makedirs(os.path.dirname(json_colliders_path), exist_ok=True)
        with open(json_colliders_path, 'w', encoding='utf-8') as jf:
            jf.write('{\n  "colliders": [\n')
            for i, c in enumerate(self.wall_colliders):
                comma = "," if i + 1 < len(self.wall_colliders) else ""
                jf.write(f'    {{"min": {c["min"]}, "max": {c["max"]}}}{comma}\n')
            jf.write('  ]\n}\n')
        print(f"[Generador] Colisionadores exportados ({len(self.wall_colliders)} cajas AABB): {json_colliders_path}")

def generate_mtl(mtl_path):
    with open(mtl_path, 'w', encoding='utf-8') as f:
        f.write("# Materiales para Pabellon de Informatica UNT (Fase 3b)\n\n")

        materials = [
            ("Mat_Piso_PlantaBaja", (0.50, 0.52, 0.55), (0.65, 0.67, 0.70), (0.15, 0.15, 0.15)),
            ("Mat_Base_Pisos1y2", (0.35, 0.38, 0.42), (0.55, 0.58, 0.62), (0.10, 0.10, 0.10)),
            ("Mat_Piso_Nivel2", (0.45, 0.48, 0.52), (0.68, 0.70, 0.74), (0.15, 0.15, 0.15)),
            ("Mat_Losa_Piso3", (0.60, 0.62, 0.65), (0.78, 0.80, 0.84), (0.25, 0.25, 0.25)),
            ("Mat_Edificio_Concreto", (0.75, 0.78, 0.82), (0.85, 0.88, 0.92), (0.30, 0.30, 0.30)),
            ("Mat_Techo_Cubierta", (0.65, 0.68, 0.72), (0.78, 0.80, 0.84), (0.20, 0.20, 0.20)),
            ("Mat_Parapeto", (0.65, 0.68, 0.72), (0.75, 0.78, 0.82), (0.20, 0.20, 0.20)),
            ("Mat_Columnas_Estructurales", (0.45, 0.48, 0.52), (0.65, 0.68, 0.72), (0.20, 0.20, 0.20)),
            ("Mat_Escaleras", (0.20, 0.22, 0.25), (0.25, 0.28, 0.32), (0.35, 0.35, 0.35)),
            ("Mat_Escaleras_Peldanos", (0.15, 0.16, 0.18), (0.22, 0.24, 0.28), (0.45, 0.45, 0.45)),
            ("Mat_Escaleras_Borde", (0.40, 0.35, 0.05), (0.95, 0.82, 0.10), (0.30, 0.30, 0.30)),
            ("Mat_Barandilla", (0.30, 0.30, 0.32), (0.85, 0.88, 0.92), (0.90, 0.90, 0.95)),
            ("Mat_Cartel_Salida", (0.15, 0.60, 0.20), (0.15, 0.95, 0.35), (0.50, 0.50, 0.50)),
            ("Mat_Pizarra", (0.20, 0.20, 0.20), (0.95, 0.95, 0.95), (0.60, 0.60, 0.60)),
            ("Mat_Mueble_Escritorio", (0.25, 0.20, 0.15), (0.65, 0.52, 0.40), (0.20, 0.20, 0.20)),
            ("Mat_Monitor_Pantalla", (0.05, 0.05, 0.08), (0.12, 0.12, 0.18), (0.80, 0.80, 0.80)),
            ("Mat_Extintor_Rojo", (0.35, 0.05, 0.05), (0.88, 0.12, 0.12), (0.60, 0.60, 0.60)),
            ("Mat_Rack_Servidor", (0.10, 0.10, 0.12), (0.20, 0.22, 0.25), (0.50, 0.50, 0.50)),
            ("Mat_Zona_Segura", (0.10, 0.65, 0.20), (0.20, 0.85, 0.35), (0.40, 0.40, 0.40))
        ]

        for name, ka, kd, ks in materials:
            f.write(f"newmtl {name}\n")
            f.write(f"Ka {ka[0]:.2f} {ka[1]:.2f} {ka[2]:.2f}\n")
            f.write(f"Kd {kd[0]:.2f} {kd[1]:.2f} {kd[2]:.2f}\n")
            f.write(f"Ks {ks[0]:.2f} {ks[1]:.2f} {ks[2]:.2f}\n")
            f.write("Ns 32.0\n")
            f.write("d 1.0\n\n")

def build_floor_walls(builder, y_base, clear_h, floor_num, e_perim, e_tab, largo, ancho, half_l, half_w):
    z_pas_norte = -1.2
    z_pas_sur = 1.2

    # Fachadas Perimetrales con ventanas continuas
    # Fachada Norte (-Z)
    builder.current_material = "Mat_Edificio_Concreto"
    builder.add_box((0.0, y_base + 0.50, -half_w + e_perim*0.5), (largo, 1.00, e_perim), is_collider=True)
    builder.add_box((0.0, y_base + clear_h - 0.20, -half_w + e_perim*0.5), (largo, 0.40, e_perim), is_collider=False) # Dintel

    # Fachada Sur (+Z)
    if floor_num == 1:
        # En Planta Baja dejamos el portal de ingreso central abierto (x in [-3.0, 3.0])
        w_side_s = (largo - 6.0) * 0.5
        x_side_so = -3.0 - w_side_s * 0.5
        x_side_se =  3.0 + w_side_s * 0.5
        builder.add_box((x_side_so, y_base + 0.50, half_w - e_perim*0.5), (w_side_s, 1.00, e_perim), is_collider=True)
        builder.add_box((x_side_so, y_base + clear_h - 0.20, half_w - e_perim*0.5), (w_side_s, 0.40, e_perim), is_collider=False)
        builder.add_box((x_side_se, y_base + 0.50, half_w - e_perim*0.5), (w_side_s, 1.00, e_perim), is_collider=True)
        builder.add_box((x_side_se, y_base + clear_h - 0.20, half_w - e_perim*0.5), (w_side_s, 0.40, e_perim), is_collider=False)
        # Dintel sobre portal de ingreso
        builder.add_box((0.0, y_base + clear_h - 0.20, half_w - e_perim*0.5), (6.0, 0.40, e_perim), is_collider=False)
    else:
        builder.add_box((0.0, y_base + 0.50,  half_w - e_perim*0.5), (largo, 1.00, e_perim), is_collider=True)
        builder.add_box((0.0, y_base + clear_h - 0.20,  half_w - e_perim*0.5), (largo, 0.40, e_perim), is_collider=False)

    # Muros Longitudinales del Pasillo Central
    # Aulas Norte (3 ambientes)
    builder.add_wall_with_door((-29.0, z_pas_norte), (-11.0, z_pas_norte), y_base, clear_h, e_tab, 0.79, 1.10, 2.20, is_collider=True)
    builder.add_wall_with_door((-11.0, z_pas_norte), ( 11.0, z_pas_norte), y_base, clear_h, e_tab, 0.50, 1.20, 2.20, is_collider=True)
    builder.add_wall_with_door(( 11.0, z_pas_norte), ( 29.0, z_pas_norte), y_base, clear_h, e_tab, 0.26, 1.10, 2.20, is_collider=True)

    # Aulas Sur (3 ambientes)
    if floor_num == 1:
        builder.add_wall_with_door((-29.0, z_pas_sur), (-14.0, z_pas_sur), y_base, clear_h, e_tab, 0.73, 1.00, 2.20, is_collider=True)
        # Gran vano abierto al Hall de Ingreso
        builder.add_wall_with_door((-14.0, z_pas_sur), (  8.0, z_pas_sur), y_base, clear_h, e_tab, 0.50, 4.00, 2.50, is_collider=True)
        builder.add_wall_with_door((  8.0, z_pas_sur), ( 29.0, z_pas_sur), y_base, clear_h, e_tab, 0.31, 1.20, 2.20, is_collider=True)
    else:
        builder.add_wall_with_door((-29.0, z_pas_sur), (-14.0, z_pas_sur), y_base, clear_h, e_tab, 0.73, 1.00, 2.20, is_collider=True)
        builder.add_wall_with_door((-14.0, z_pas_sur), (  8.0, z_pas_sur), y_base, clear_h, e_tab, 0.40, 1.10, 2.20, is_collider=True)
        builder.add_wall_with_door((  8.0, z_pas_sur), ( 29.0, z_pas_sur), y_base, clear_h, e_tab, 0.31, 1.20, 2.20, is_collider=True)

    # Tabiques divisorios transversales entre aulas
    builder.add_box((-11.0, y_base + clear_h*0.5, -(half_w + 1.2)*0.5), (e_tab, clear_h, half_w - 1.2), is_collider=True)
    builder.add_box(( 11.0, y_base + clear_h*0.5, -(half_w + 1.2)*0.5), (e_tab, clear_h, half_w - 1.2), is_collider=True)
    builder.add_box((-14.0, y_base + clear_h*0.5,  (half_w + 1.2)*0.5), (e_tab, clear_h, half_w - 1.2), is_collider=True)
    builder.add_box((  8.0, y_base + clear_h*0.5,  (half_w + 1.2)*0.5), (e_tab, clear_h, half_w - 1.2), is_collider=True)

    # Puertas de acceso a cajas de escaleras en los extremos del pasillo
    builder.add_wall_with_door((-29.0, -1.6), (-29.0, 1.6), y_base, clear_h, e_tab, 0.50, 1.60, 2.20, is_collider=True)
    builder.add_wall_with_door(( 29.0, -1.6), ( 29.0, 1.6), y_base, clear_h, e_tab, 0.50, 1.60, 2.20, is_collider=True)

    # Muros de cierre de aulas en extremos Oeste y Este (x = -29.0 y x = 29.0)
    w_end_wall = half_w - 1.6
    z_end_n = -(half_w + 1.6) * 0.5
    z_end_s =  (half_w + 1.6) * 0.5
    builder.add_box((-29.0, y_base + clear_h*0.5, z_end_n), (e_tab, clear_h, w_end_wall), is_collider=True)
    builder.add_box((-29.0, y_base + clear_h*0.5, z_end_s), (e_tab, clear_h, w_end_wall), is_collider=True)
    builder.add_box(( 29.0, y_base + clear_h*0.5, z_end_n), (e_tab, clear_h, w_end_wall), is_collider=True)
    builder.add_box(( 29.0, y_base + clear_h*0.5, z_end_s), (e_tab, clear_h, w_end_wall), is_collider=True)

    # Columnas estructurales del pasillo (16 columnas)
    builder.current_material = "Mat_Columnas_Estructurales"
    for col_x in [-28.0, -20.0, -12.0, -4.0, 4.0, 12.0, 20.0, 28.0]:
        builder.add_box((col_x, y_base + clear_h*0.5, -1.3), (0.4, clear_h, 0.6), is_collider=True)
        builder.add_box((col_x, y_base + clear_h*0.5,  1.3), (0.4, clear_h, 0.6), is_collider=True)

    # MOBILIARIO Y PROPS REALES
    # 1. Pizarras blancas en las aulas
    builder.current_material = "Mat_Pizarra"
    for px in [-20.0, 0.0, 20.0]:
        builder.add_box((px, y_base + 1.60, -half_w + 0.30), (3.60, 1.20, 0.04))
    for px in [-21.5, -3.0, 18.5]:
        builder.add_box((px, y_base + 1.60, half_w - 0.30), (3.60, 1.20, 0.04))

    # 2. Pupitres / Mesas y Computadoras
    if floor_num == 2:
        for room_x in [-20.0, 0.0, 20.0]:
            for row_z in [-3.8, -6.0, -8.2]:
                for desk_dx in [-2.5, 0.0, 2.5]:
                    builder.current_material = "Mat_Mueble_Escritorio"
                    builder.add_box((room_x + desk_dx, y_base + 0.38, row_z), (1.20, 0.74, 0.55), is_collider=True)
        for room_x in [-21.5, 18.5]:
            for row_z in [3.8, 6.0, 8.2]:
                for desk_dx in [-2.5, 0.0, 2.5]:
                    builder.current_material = "Mat_Mueble_Escritorio"
                    builder.add_box((room_x + desk_dx, y_base + 0.38, row_z), (1.20, 0.74, 0.55), is_collider=True)
    elif floor_num in [1, 3]:
        for room_x in [-20.0, 0.0, 20.0]:
            for row_z in [-4.2, -7.2]:
                for desk_dx in [-2.4, 0.0, 2.4]:
                    builder.current_material = "Mat_Mueble_Escritorio"
                    builder.add_box((room_x + desk_dx, y_base + 0.38, row_z), (1.40, 0.74, 0.65), is_collider=True)
                    builder.current_material = "Mat_Monitor_Pantalla"
                    builder.add_box((room_x + desk_dx, y_base + 0.95, row_z - 0.15), (0.50, 0.35, 0.06))

    # 3. Racks de Servidores en el Data Center (Piso 3 sur)
    if floor_num == 3:
        builder.current_material = "Mat_Rack_Servidor"
        for rack_x in [-3.0, -1.2, 0.6, 2.4]:
            builder.add_box((rack_x, y_base + 1.10, 5.5), (0.80, 2.20, 0.90), is_collider=True)

    # 4. Extintores de Incendios en los pasillos
    builder.current_material = "Mat_Extintor_Rojo"
    builder.add_box((-28.5, y_base + 1.30, z_pas_norte - 0.10), (0.22, 0.55, 0.18))
    builder.add_box(( 28.5, y_base + 1.30, z_pas_norte - 0.10), (0.22, 0.55, 0.18))
    builder.add_box((  0.0, y_base + 1.30, z_pas_sur + 0.10),   (0.22, 0.55, 0.18))

    # 5. Carteles luminosos de salida de emergencia verdes
    builder.current_material = "Mat_Cartel_Salida"
    builder.add_box((-29.0, y_base + 2.40, 0.0), (0.06, 0.28, 0.90))
    builder.add_box(( 29.0, y_base + 2.40, 0.0), (0.06, 0.28, 0.90))


def build_full_pavilion(data, obj_path):
    builder = OBJBuilder()

    largo = 69.28
    ancho = 22.90
    h_piso = 3.00       # Altura por piso dictada por el usuario Joserh Kent: 3.00 m
    clear_h = 2.80      # Altura interior libre neta
    e_perim = 0.25
    e_tab = 0.15
    half_l = largo * 0.5 # 34.64 m
    half_w = ancho * 0.5 # 11.45 m

    # 1. PLANTA BAJA (Nivel 0.00 m) y Explanada Exterior
    builder.current_material = "Mat_Piso_PlantaBaja"
    builder.add_box((0.0, -0.15, 0.0), (largo + 8.0, 0.30, ancho + 14.0), uv_scale=0.2)

    # Zona Segura Exterior (Punto de Encuentro en Planta Baja)
    builder.current_material = "Mat_Zona_Segura"
    builder.add_box((0.0, 0.02, 16.0), (16.0, 0.04, 8.0), uv_scale=0.5)

    # 2. PISO 1 (PLANTA BAJA: y in [0.00, 3.00] m) - ACCESIBLE Y RECORRIBLE
    build_floor_walls(builder, 0.00, clear_h, 1, e_perim, e_tab, largo, ancho, half_l, half_w)

    # Losa de entrepiso Piso 2 (y in [2.80, 3.00] m)
    builder.current_material = "Mat_Piso_Nivel2"
    builder.add_box((0.0, 2.90, 0.0), (58.0, 0.20, ancho), uv_scale=0.5)

    # 3. PISO 2 (y in [3.00, 6.00] m) - ACCESIBLE Y RECORRIBLE
    build_floor_walls(builder, 3.00, clear_h, 2, e_perim, e_tab, largo, ancho, half_l, half_w)

    # Losa de entrepiso Piso 3 (y in [5.80, 6.00] m)
    builder.current_material = "Mat_Losa_Piso3"
    builder.add_box((0.0, 5.90, 0.0), (58.0, 0.20, ancho), uv_scale=0.5)

    # 4. PISO 3 (y in [6.00, 9.00] m) - ACCESIBLE Y RECORRIBLE
    build_floor_walls(builder, 6.00, clear_h, 3, e_perim, e_tab, largo, ancho, half_l, half_w)

    # 5. CAJAS DE ESCALERAS ENVOLVENTES (OESTE Y ESTE)
    w_caja_x = half_l - 29.0 # 5.64 m
    x_caja_o = -(29.0 + half_l) * 0.5 # -31.82 m
    x_caja_e =  (29.0 + half_l) * 0.5 #  31.82 m
    h_caja = 9.00 # Altura envolvente hasta cubierta

    builder.current_material = "Mat_Edificio_Concreto"
    # Muros laterales Norte de las cajas de escaleras
    builder.add_box((x_caja_o, h_caja*0.5, -half_w + e_perim*0.5), (w_caja_x, h_caja, e_perim), is_collider=True)
    builder.add_box((x_caja_e, h_caja*0.5, -half_w + e_perim*0.5), (w_caja_x, h_caja, e_perim), is_collider=True)

    # Muros laterales Sur con puertas de salida exterior en Planta Baja hacia explanada
    builder.add_wall_with_door((-half_l, half_w - e_perim*0.5), (-29.0, half_w - e_perim*0.5), 0.0, h_caja, e_perim, 0.80, 1.80, 2.40, is_collider=True)
    builder.add_wall_with_door(( 29.0, half_w - e_perim*0.5), ( half_l, half_w - e_perim*0.5), 0.0, h_caja, e_perim, 0.20, 1.80, 2.40, is_collider=True)

    # Muros interiores laterales de cerramiento de caja de escaleras (ancho de caja 4.40 m)
    builder.add_box((x_caja_o, h_caja*0.5, -2.20), (w_caja_x, h_caja, e_tab), is_collider=True)
    builder.add_box((x_caja_o, h_caja*0.5,  2.20), (w_caja_x, h_caja, e_tab), is_collider=True)
    builder.add_box((x_caja_e, h_caja*0.5, -2.20), (w_caja_x, h_caja, e_tab), is_collider=True)
    builder.add_box((x_caja_e, h_caja*0.5,  2.20), (w_caja_x, h_caja, e_tab), is_collider=True)

    # Losas de piso en las alas norte y sur de los extremos (áreas de servicios / depósitos)
    w_wing_z = half_w - 2.20
    z_wing_n = -(half_w + 2.20) * 0.5
    z_wing_s =  (half_w + 2.20) * 0.5
    for y_floor in [2.90, 5.90]:
        builder.add_box((x_caja_o, y_floor, z_wing_n), (w_caja_x, 0.20, w_wing_z), uv_scale=0.5)
        builder.add_box((x_caja_o, y_floor, z_wing_s), (w_caja_x, 0.20, w_wing_z), uv_scale=0.5)
        builder.add_box((x_caja_e, y_floor, z_wing_n), (w_caja_x, 0.20, w_wing_z), uv_scale=0.5)
        builder.add_box((x_caja_e, y_floor, z_wing_s), (w_caja_x, 0.20, w_wing_z), uv_scale=0.5)

    # Muros extremos Oeste y Este (cerramientos perimetrales)
    builder.add_box((-half_l + e_perim*0.5, h_caja*0.5, 0.0), (e_perim, h_caja, ancho), is_collider=True)
    builder.add_box(( half_l - e_perim*0.5, h_caja*0.5, 0.0), (e_perim, h_caja, ancho), is_collider=True)

    # 6. LOSA DE TECHO / CUBIERTA Y PARAPETO DE AZOTEA (y in [8.80, 10.00] m)
    builder.current_material = "Mat_Techo_Cubierta"
    builder.add_box((0.0, 8.90, 0.0), (largo, 0.20, ancho), uv_scale=0.5)

    # Parapeto perimetral de seguridad en azotea (altura 1.0 m)
    builder.current_material = "Mat_Parapeto"
    builder.add_box((0.0, 9.50, -half_w + e_perim*0.5), (largo, 1.00, e_perim), is_collider=True)
    builder.add_box((0.0, 9.50,  half_w - e_perim*0.5), (largo, 1.00, e_perim), is_collider=True)
    builder.add_box((-half_l + e_perim*0.5, 9.50, 0.0), (e_perim, 1.00, ancho), is_collider=True)
    builder.add_box(( half_l - e_perim*0.5, 9.50, 0.0), (e_perim, 1.00, ancho), is_collider=True)

    # 7. ESCALERAS CONTINUAS DE 3 PISOS (Piso 3 a Planta Baja: y = 6.00 m a 0.00 m)
    builder.current_material = "Mat_Escaleras"
    w_landing_z = 4.30
    w_flight = 1.50
    z_desc = -1.00
    z_asce =  1.00

    # Muros centrales cortafuego divisorios entre tramos de subida y bajada (h = 9.00 m)
    builder.current_material = "Mat_Edificio_Concreto"
    builder.add_box((-32.0, 4.50, 0.0), (3.00, 9.00, 0.30), is_collider=True) # Muro central Oeste
    builder.add_box(( 32.0, 4.50, 0.0), (3.00, 9.00, 0.30), is_collider=True) # Muro central Este

    # Cerramiento macizo bajo escalera en Planta Baja (impide entrar al crawlspace de gálibo bajo < 1.80m)
    builder.add_box((-34.05, 0.70, 0.0), (1.10, 1.40, w_landing_z), is_collider=True) # Bajo Descanso 2 Oeste
    builder.add_box(( 34.05, 0.70, 0.0), (1.10, 1.40, w_landing_z), is_collider=True) # Bajo Descanso 2 Este

    # Escalera Oeste (4 tramos con descansos continuos)
    # Descanso Piso 3 (y=6.00 m)
    builder.current_material = "Mat_Escaleras"
    builder.add_box((-29.75, 5.90, 0.0), (1.50, 0.20, w_landing_z))
    # Tramo 1: Piso 3 (y=6.00 m) -> Descanso 1 (y=4.50 m)
    builder.add_stair_flight((-30.5, 6.00, z_desc), (-33.5, 4.50, z_desc), w_flight)
    builder.add_box((-34.05, 4.35, 0.0), (1.10, 0.30, w_landing_z)) # Descanso intermedio 1 (Piso 2.5) con viga

    # Tramo 2: Descanso 1 (y=4.50 m) -> Piso 2 (y=3.00 m)
    builder.add_stair_flight((-33.5, 4.50, z_asce), (-30.5, 3.00, z_asce), w_flight)
    builder.add_box((-29.75, 2.90, 0.0), (1.50, 0.20, w_landing_z)) # Descanso Nivel Piso 2

    # Tramo 3: Piso 2 (y=3.00 m) -> Descanso 2 (y=1.50 m)
    builder.add_stair_flight((-30.5, 3.00, z_desc), (-33.5, 1.50, z_desc), w_flight)
    builder.add_box((-34.05, 1.35, 0.0), (1.10, 0.30, w_landing_z)) # Descanso intermedio 2 (Piso 1.5) con viga

    # Tramo 4: Descanso 2 (y=1.50 m) -> Planta Baja (y=0.00 m)
    builder.add_stair_flight((-33.5, 1.50, z_asce), (-30.5, 0.00, z_asce), w_flight)

    # Escalera Este (4 tramos con descansos continuos)
    # Descanso Piso 3 (y=6.00 m)
    builder.add_box((29.75, 5.90, 0.0), (1.50, 0.20, w_landing_z))
    # Tramo 1: Piso 3 (y=6.00 m) -> Descanso 1 (y=4.50 m)
    builder.add_stair_flight((30.5, 6.00, z_desc), (33.5, 4.50, z_desc), w_flight)
    builder.add_box((34.05, 4.35, 0.0), (1.10, 0.30, w_landing_z))

    # Tramo 2: Descanso 1 (y=4.50 m) -> Piso 2 (y=3.00 m)
    builder.add_stair_flight((33.5, 4.50, z_asce), (30.5, 3.00, z_asce), w_flight)
    builder.add_box((29.75, 2.90, 0.0), (1.50, 0.20, w_landing_z))

    # Tramo 3: Piso 2 (y=3.00 m) -> Descanso 2 (y=1.50 m)
    builder.add_stair_flight((30.5, 3.00, z_desc), (33.5, 1.50, z_desc), w_flight)
    builder.add_box((34.05, 1.35, 0.0), (1.10, 0.30, w_landing_z))

    # Tramo 4: Descanso 2 (y=1.50 m) -> Planta Baja (y=0.00 m)
    builder.add_stair_flight((33.5, 1.50, z_asce), (30.5, 0.00, z_asce), w_flight)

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
