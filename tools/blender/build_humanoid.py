#!/usr/bin/env python3
"""
build_humanoid.py
Genera una malla 3D anatómica de Avatar Humanoide completo (cabeza, cabello, cuello,
torso, cinturón, brazos, manos, piernas y zapatos) en formato Wavefront OBJ y MTL.
"""

import os
import math

class OBJHumanoidBuilder:
    def __init__(self):
        self.vertices = []
        self.normals = []
        self.uvs = []
        self.faces = [] # (material_name, [(v, vt, vn), ...])
        self.current_material = "Mat_Humanoid_Shirt"

    def add_box(self, center, size, uv_scale=1.0):
        cx, cy, cz = center
        sx, sy, sz = size
        hx, hy, hz = sx * 0.5, sy * 0.5, sz * 0.5

        # 8 esquinas
        corners = [
            (cx - hx, cy - hy, cz - hz), # 0: LBB
            (cx + hx, cy - hy, cz - hz), # 1: RBB
            (cx + hx, cy + hy, cz - hz), # 2: RTB
            (cx - hx, cy + hy, cz - hz), # 3: LTB
            (cx - hx, cy - hy, cz + hz), # 4: LBF
            (cx + hx, cy - hy, cz + hz), # 5: RBF
            (cx + hx, cy + hy, cz + hz), # 6: RTF
            (cx - hx, cy + hy, cz + hz), # 7: LTF
        ]

        # 6 caras (cada una 2 triángulos)
        face_defs = [
            # Frontal (+Z)
            ([4, 5, 6, 7], (0, 0, 1), [(0, 0), (sx*uv_scale, 0), (sx*uv_scale, sy*uv_scale), (0, sy*uv_scale)]),
            # Posterior (-Z)
            ([1, 0, 3, 2], (0, 0, -1), [(0, 0), (sx*uv_scale, 0), (sx*uv_scale, sy*uv_scale), (0, sy*uv_scale)]),
            # Superior (+Y)
            ([7, 6, 2, 3], (0, 1, 0), [(0, 0), (sx*uv_scale, 0), (sx*uv_scale, sz*uv_scale), (0, sz*uv_scale)]),
            # Inferior (-Y)
            ([0, 1, 5, 4], (0, -1, 0), [(0, 0), (sx*uv_scale, 0), (sx*uv_scale, sz*uv_scale), (0, sz*uv_scale)]),
            # Derecha (+X)
            ([5, 1, 2, 6], (1, 0, 0), [(0, 0), (sz*uv_scale, 0), (sz*uv_scale, sy*uv_scale), (0, sy*uv_scale)]),
            # Izquierda (-X)
            ([0, 4, 7, 3], (-1, 0, 0), [(0, 0), (sz*uv_scale, 0), (sz*uv_scale, sy*uv_scale), (0, sy*uv_scale)]),
        ]

        for quad_idx, norm, uvs_quad in face_defs:
            v_start = len(self.vertices) + 1
            vn_idx = len(self.normals) + 1
            self.normals.append(norm)

            vt_indices = []
            for uv in uvs_quad:
                self.uvs.append(uv)
                vt_indices.append(len(self.uvs))

            for idx in quad_idx:
                self.vertices.append(corners[idx])

            # Triángulo 1
            self.faces.append((self.current_material, [
                (v_start + 0, vt_indices[0], vn_idx),
                (v_start + 1, vt_indices[1], vn_idx),
                (v_start + 2, vt_indices[2], vn_idx),
            ]))
            # Triángulo 2
            self.faces.append((self.current_material, [
                (v_start + 0, vt_indices[0], vn_idx),
                (v_start + 2, vt_indices[2], vn_idx),
                (v_start + 3, vt_indices[3], vn_idx),
            ]))

    def add_cylinder(self, p_bottom, p_top, radius_bottom, radius_top, segments=12):
        bx, by, bz = p_bottom
        tx, ty, tz = p_top

        dx = tx - bx
        dy = ty - by
        dz = tz - bz
        height = math.sqrt(dx*dx + dy*dy + dz*dz)
        if height < 1e-4:
            return

        bot_ring = []
        top_ring = []

        for i in range(segments):
            angle = 2.0 * math.pi * float(i) / float(segments)
            ca = math.cos(angle)
            sa = math.sin(angle)

            px_b = bx + radius_bottom * ca
            py_b = by
            pz_b = bz + radius_bottom * sa

            px_t = tx + radius_top * ca
            py_t = ty
            pz_t = tz + radius_top * sa

            bot_ring.append((px_b, py_b, pz_b))
            top_ring.append((px_t, py_t, pz_t))

        # Añadir quads a lo largo de las paredes
        for i in range(segments):
            i_next = (i + 1) % segments
            v_b1 = bot_ring[i]
            v_b2 = bot_ring[i_next]
            v_t1 = top_ring[i]
            v_t2 = top_ring[i_next]

            # Calcular normal radial aproximada
            angle_mid = 2.0 * math.pi * (float(i) + 0.5) / float(segments)
            norm = (math.cos(angle_mid), 0.0, math.sin(angle_mid))

            v_start = len(self.vertices) + 1
            self.vertices.extend([v_b1, v_b2, v_t2, v_t1])

            vn_idx = len(self.normals) + 1
            self.normals.append(norm)

            vt_start = len(self.uvs) + 1
            self.uvs.extend([(0, 0), (1, 0), (1, 1), (0, 1)])

            self.faces.append((self.current_material, [
                (v_start + 0, vt_start + 0, vn_idx),
                (v_start + 1, vt_start + 1, vn_idx),
                (v_start + 2, vt_start + 2, vn_idx),
            ]))
            self.faces.append((self.current_material, [
                (v_start + 0, vt_start + 0, vn_idx),
                (v_start + 2, vt_start + 2, vn_idx),
                (v_start + 3, vt_start + 3, vn_idx),
            ]))

    def export_obj(self, filename, mtl_filename):
        os.makedirs(os.path.dirname(filename), exist_ok=True)
        with open(filename, 'w', encoding='utf-8') as f:
            f.write("# Wavefront OBJ: Avatar Humanoide 3D para Evacuacion y Gemelo Digital UNT\n")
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


def generate_humanoid_mtl(mtl_path):
    with open(mtl_path, 'w', encoding='utf-8') as f:
        f.write("# Materiales para Avatar Humanoide (Gemelo Digital UNT)\n\n")
        materials = [
            ("Mat_Humanoid_Skin", (0.35, 0.28, 0.22), (0.85, 0.68, 0.54), (0.15, 0.15, 0.15)),
            ("Mat_Humanoid_Hair", (0.15, 0.12, 0.10), (0.22, 0.16, 0.14), (0.05, 0.05, 0.05)),
            ("Mat_Humanoid_Shirt", (0.25, 0.35, 0.45), (0.45, 0.65, 0.85), (0.25, 0.25, 0.25)),
            ("Mat_Humanoid_Pants", (0.15, 0.20, 0.30), (0.25, 0.32, 0.48), (0.10, 0.10, 0.10)),
            ("Mat_Humanoid_Shoes", (0.10, 0.10, 0.10), (0.18, 0.18, 0.18), (0.30, 0.30, 0.30)),
            ("Mat_Humanoid_Belt", (0.10, 0.10, 0.10), (0.15, 0.15, 0.15), (0.50, 0.50, 0.50)),
            ("Mat_Humanoid_Eyes", (0.05, 0.05, 0.05), (0.10, 0.10, 0.10), (0.80, 0.80, 0.80))
        ]
        for name, ka, kd, ks in materials:
            f.write(f"newmtl {name}\n")
            f.write(f"Ka {ka[0]:.2f} {ka[1]:.2f} {ka[2]:.2f}\n")
            f.write(f"Kd {kd[0]:.2f} {kd[1]:.2f} {kd[2]:.2f}\n")
            f.write(f"Ks {ks[0]:.2f} {ks[1]:.2f} {ks[2]:.2f}\n")
            f.write("Ns 32.0\n")
            f.write("d 1.0\n\n")


def build_humanoid(obj_path):
    builder = OBJHumanoidBuilder()

    # 1. CABEZA Y CARA
    # Cabeza principal
    builder.current_material = "Mat_Humanoid_Skin"
    builder.add_box((0.0, 1.58, 0.0), (0.22, 0.24, 0.22))
    # Nariz
    builder.add_box((0.0, 1.56, 0.12), (0.04, 0.06, 0.04))
    # Ojos
    builder.current_material = "Mat_Humanoid_Eyes"
    builder.add_box((-0.05, 1.60, 0.115), (0.04, 0.03, 0.02))
    builder.add_box(( 0.05, 1.60, 0.115), (0.04, 0.03, 0.02))

    # Cabello estilizado (capa superior, laterales y posterior)
    builder.current_material = "Mat_Humanoid_Hair"
    builder.add_box((0.0, 1.70, -0.01), (0.24, 0.06, 0.24)) # Superior
    builder.add_box((0.0, 1.62, -0.10), (0.23, 0.18, 0.05)) # Posterior
    builder.add_box((-0.115, 1.62, 0.0), (0.03, 0.16, 0.20)) # Lateral izq
    builder.add_box(( 0.115, 1.62, 0.0), (0.03, 0.16, 0.20)) # Lateral der

    # Cuello
    builder.current_material = "Mat_Humanoid_Skin"
    builder.add_cylinder((0.0, 1.40, 0.0), (0.0, 1.48, 0.0), 0.065, 0.065, segments=10)

    # 2. TORSO Y PECHO (Camisa / Jersey)
    builder.current_material = "Mat_Humanoid_Shirt"
    # Pecho y Hombros
    builder.add_box((0.0, 1.28, 0.0), (0.44, 0.24, 0.24))
    # Abdomen
    builder.add_box((0.0, 1.08, 0.0), (0.38, 0.18, 0.22))

    # Cinturón
    builder.current_material = "Mat_Humanoid_Belt"
    builder.add_box((0.0, 0.96, 0.0), (0.39, 0.06, 0.23))
    # Hebilla
    builder.current_material = "Mat_Humanoid_Eyes"
    builder.add_box((0.0, 0.96, 0.12), (0.08, 0.05, 0.02))

    # Caderas / Pelvis
    builder.current_material = "Mat_Humanoid_Pants"
    builder.add_box((0.0, 0.88, 0.0), (0.38, 0.12, 0.22))

    # 3. BRAZOS Y MANOS (Izquierdo y Derecho)
    for sign in [-1.0, 1.0]:
        arm_x = sign * 0.27
        # Hombro
        builder.current_material = "Mat_Humanoid_Shirt"
        builder.add_box((arm_x, 1.34, 0.0), (0.12, 0.12, 0.14))
        # Brazo superior
        builder.add_cylinder((arm_x, 1.10, 0.0), (arm_x, 1.30, 0.0), 0.055, 0.060, segments=8)

        # Antebrazo
        builder.current_material = "Mat_Humanoid_Skin"
        builder.add_cylinder((arm_x, 0.85, 0.0), (arm_x, 1.10, 0.0), 0.048, 0.055, segments=8)

        # Mano y Muñeca
        builder.add_box((arm_x, 0.77, 0.02), (0.07, 0.12, 0.08))

    # 4. PIERNAS Y ZAPATOS (Izquierda y Derecha)
    for sign in [-1.0, 1.0]:
        leg_x = sign * 0.11

        # Muslo (Pantalón)
        builder.current_material = "Mat_Humanoid_Pants"
        builder.add_cylinder((leg_x, 0.48, 0.0), (leg_x, 0.84, 0.0), 0.080, 0.090, segments=10)

        # Rodilla / Pantorrilla (Pantalón)
        builder.add_cylinder((leg_x, 0.12, 0.0), (leg_x, 0.48, 0.0), 0.068, 0.078, segments=10)

        # Zapatos / Zapatillas deportivas
        builder.current_material = "Mat_Humanoid_Shoes"
        # Empeine y talón
        builder.add_box((leg_x, 0.06, 0.04), (0.12, 0.10, 0.24))
        # Suela deportiva blanca
        builder.current_material = "Mat_Humanoid_Belt"
        builder.add_box((leg_x, 0.015, 0.04), (0.125, 0.03, 0.25))

    mtl_path = os.path.splitext(obj_path)[0] + ".mtl"
    generate_humanoid_mtl(mtl_path)
    builder.export_obj(obj_path, os.path.basename(mtl_path))
    print(f"[Humanoid Generator] Modelo Humanoide guardado en: {obj_path}")


if __name__ == "__main__":
    out_obj = "assets/models/humanoid.obj"
    build_humanoid(out_obj)
