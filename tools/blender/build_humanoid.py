#!/usr/bin/env python3
"""
build_humanoid.py
Genera mallas 3D anatómicas de alta fidelidad para los 5 integrantes del equipo:
- Joserh Kent (Líder)
- Jean Pierre
- Joaquin Charcape
- Alex Velasquez
- Arnold Vasquez
Con cabeza, ojos con esclera y pupila, cejas, boca, orejas, cabello estilizado, cuello,
cuello de camisa, torso, cinturón con hebilla metálica, brazos, manos con pulgar,
pantalones con forma de rodilla y zapatillas deportivas con suela.
"""

import os
import math

class OBJHumanoidBuilder:
    def __init__(self):
        self.vertices = []
        self.normals = []
        self.uvs = []
        self.faces = []
        self.current_material = "Mat_Humanoid_Shirt"

    def add_box(self, center, size, uv_scale=1.0):
        cx, cy, cz = center
        sx, sy, sz = size
        hx, hy, hz = sx * 0.5, sy * 0.5, sz * 0.5

        corners = [
            (cx - hx, cy - hy, cz - hz), # 0
            (cx + hx, cy - hy, cz - hz), # 1
            (cx + hx, cy + hy, cz - hz), # 2
            (cx - hx, cy + hy, cz - hz), # 3
            (cx - hx, cy - hy, cz + hz), # 4
            (cx + hx, cy - hy, cz + hz), # 5
            (cx + hx, cy + hy, cz + hz), # 6
            (cx - hx, cy + hy, cz + hz), # 7
        ]

        face_defs = [
            ([4, 5, 6, 7], (0, 0, 1), [(0, 0), (sx*uv_scale, 0), (sx*uv_scale, sy*uv_scale), (0, sy*uv_scale)]),
            ([1, 0, 3, 2], (0, 0, -1), [(0, 0), (sx*uv_scale, 0), (sx*uv_scale, sy*uv_scale), (0, sy*uv_scale)]),
            ([7, 6, 2, 3], (0, 1, 0), [(0, 0), (sx*uv_scale, 0), (sx*uv_scale, sz*uv_scale), (0, sz*uv_scale)]),
            ([0, 1, 5, 4], (0, -1, 0), [(0, 0), (sx*uv_scale, 0), (sx*uv_scale, sz*uv_scale), (0, sz*uv_scale)]),
            ([5, 1, 2, 6], (1, 0, 0), [(0, 0), (sz*uv_scale, 0), (sz*uv_scale, sy*uv_scale), (0, sy*uv_scale)]),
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

            self.faces.append((self.current_material, [
                (v_start + 0, vt_indices[0], vn_idx),
                (v_start + 1, vt_indices[1], vn_idx),
                (v_start + 2, vt_indices[2], vn_idx),
            ]))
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
        if height < 1e-4: return

        bot_ring = []
        top_ring = []
        for i in range(segments):
            angle = 2.0 * math.pi * float(i) / float(segments)
            ca = math.cos(angle)
            sa = math.sin(angle)
            bot_ring.append((bx + radius_bottom * ca, by, bz + radius_bottom * sa))
            top_ring.append((tx + radius_top * ca, ty, tz + radius_top * sa))

        for i in range(segments):
            i_next = (i + 1) % segments
            v_b1 = bot_ring[i]
            v_b2 = bot_ring[i_next]
            v_t1 = top_ring[i]
            v_t2 = top_ring[i_next]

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
            f.write("# Wavefront OBJ: Avatar Humanoide 3D Anatomico Real\n")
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


def generate_humanoid_mtl(mtl_path, shirt_kd, hair_kd, pants_kd):
    with open(mtl_path, 'w', encoding='utf-8') as f:
        f.write("# Materiales para Avatar Humanoide Real\n\n")

        materials = [
            ("Mat_Humanoid_Skin", (0.35, 0.28, 0.22), (0.88, 0.72, 0.58), (0.15, 0.15, 0.15)),
            ("Mat_Humanoid_Hair", (0.12, 0.08, 0.06), hair_kd, (0.10, 0.10, 0.10)),
            ("Mat_Humanoid_EyeWhite", (0.30, 0.30, 0.30), (0.95, 0.95, 0.95), (0.80, 0.80, 0.80)),
            ("Mat_Humanoid_EyePupil", (0.05, 0.05, 0.05), (0.08, 0.08, 0.10), (0.90, 0.90, 0.90)),
            ("Mat_Humanoid_Mouth", (0.25, 0.12, 0.10), (0.65, 0.32, 0.28), (0.10, 0.10, 0.10)),
            ("Mat_Humanoid_Shirt", (0.20, 0.25, 0.30), shirt_kd, (0.30, 0.30, 0.30)),
            ("Mat_Humanoid_Pants", (0.15, 0.18, 0.22), pants_kd, (0.15, 0.15, 0.15)),
            ("Mat_Humanoid_Belt", (0.10, 0.10, 0.10), (0.15, 0.12, 0.10), (0.40, 0.40, 0.40)),
            ("Mat_Humanoid_Buckle", (0.30, 0.30, 0.30), (0.85, 0.85, 0.88), (0.95, 0.95, 0.95)),
            ("Mat_Humanoid_Shoes", (0.10, 0.10, 0.10), (0.15, 0.15, 0.15), (0.30, 0.30, 0.30)),
            ("Mat_Humanoid_Sole", (0.30, 0.30, 0.30), (0.92, 0.92, 0.92), (0.50, 0.50, 0.50))
        ]

        for name, ka, kd, ks in materials:
            f.write(f"newmtl {name}\n")
            f.write(f"Ka {ka[0]:.2f} {ka[1]:.2f} {ka[2]:.2f}\n")
            f.write(f"Kd {kd[0]:.2f} {kd[1]:.2f} {kd[2]:.2f}\n")
            f.write(f"Ks {ks[0]:.2f} {ks[1]:.2f} {ks[2]:.2f}\n")
            f.write("Ns 32.0\n")
            f.write("d 1.0\n\n")


def build_humanoid_mesh(obj_path, shirt_color, hair_color, pants_color):
    builder = OBJHumanoidBuilder()

    # 1. CABEZA Y CARA
    # Cráneo principal (tono de piel natural)
    builder.current_material = "Mat_Humanoid_Skin"
    builder.add_box((0.0, 1.58, 0.0), (0.20, 0.22, 0.20))

    # Ojos con esclera blanca y pupila negra
    # Esclera blanca
    builder.current_material = "Mat_Humanoid_EyeWhite"
    builder.add_box((-0.05, 1.60, 0.102), (0.045, 0.035, 0.01))
    builder.add_box(( 0.05, 1.60, 0.102), (0.045, 0.035, 0.01))
    # Pupilas
    builder.current_material = "Mat_Humanoid_EyePupil"
    builder.add_box((-0.05, 1.60, 0.108), (0.022, 0.022, 0.01))
    builder.add_box(( 0.05, 1.60, 0.108), (0.022, 0.022, 0.01))

    # Cejas
    builder.current_material = "Mat_Humanoid_Hair"
    builder.add_box((-0.05, 1.635, 0.105), (0.05, 0.015, 0.012))
    builder.add_box(( 0.05, 1.635, 0.105), (0.05, 0.015, 0.012))

    # Nariz
    builder.current_material = "Mat_Humanoid_Skin"
    builder.add_box((0.0, 1.56, 0.11), (0.035, 0.05, 0.025))

    # Boca
    builder.current_material = "Mat_Humanoid_Mouth"
    builder.add_box((0.0, 1.505, 0.102), (0.07, 0.018, 0.01))

    # Orejas
    builder.current_material = "Mat_Humanoid_Skin"
    builder.add_box((-0.105, 1.58, 0.0), (0.02, 0.06, 0.04))
    builder.add_box(( 0.105, 1.58, 0.0), (0.02, 0.06, 0.04))

    # Cabello estilizado (volumen superior con flequillo y laterales)
    builder.current_material = "Mat_Humanoid_Hair"
    builder.add_box((0.0, 1.70, -0.01), (0.22, 0.05, 0.22)) # Superior
    builder.add_box((0.0, 1.685, 0.08), (0.21, 0.04, 0.06)) # Flequillo frontal
    builder.add_box((0.0, 1.60, -0.095), (0.21, 0.16, 0.04)) # Posterior nuca
    builder.add_box((-0.105, 1.62, 0.01), (0.025, 0.14, 0.18)) # Patilla izq
    builder.add_box(( 0.105, 1.62, 0.01), (0.025, 0.14, 0.18)) # Patilla der

    # Cuello
    builder.current_material = "Mat_Humanoid_Skin"
    builder.add_cylinder((0.0, 1.42, 0.0), (0.0, 1.48, 0.0), 0.060, 0.060, segments=10)

    # 2. TORSO Y PECHO (Camisa / Prenda con Color Distintivo)
    builder.current_material = "Mat_Humanoid_Shirt"
    # Cuello de camisa
    builder.add_box((0.0, 1.43, 0.0), (0.16, 0.04, 0.14))
    # Pecho y hombros
    builder.add_box((0.0, 1.29, 0.0), (0.42, 0.24, 0.22))
    # Abdomen
    builder.add_box((0.0, 1.10, 0.0), (0.36, 0.16, 0.20))

    # Cinturón
    builder.current_material = "Mat_Humanoid_Belt"
    builder.add_box((0.0, 0.98, 0.0), (0.37, 0.06, 0.21))
    # Hebilla metálica plateada
    builder.current_material = "Mat_Humanoid_Buckle"
    builder.add_box((0.0, 0.98, 0.11), (0.08, 0.05, 0.02))

    # Caderas / Pelvis (Pantalón)
    builder.current_material = "Mat_Humanoid_Pants"
    builder.add_box((0.0, 0.90, 0.0), (0.36, 0.12, 0.20))

    # 3. BRAZOS Y MANOS (Izquierdo y Derecho)
    for sign in [-1.0, 1.0]:
        arm_x = sign * 0.25
        # Hombro (Camisa)
        builder.current_material = "Mat_Humanoid_Shirt"
        builder.add_box((arm_x, 1.34, 0.0), (0.10, 0.12, 0.13))
        # Manga superior
        builder.add_cylinder((arm_x, 1.15, 0.0), (arm_x, 1.30, 0.0), 0.052, 0.058, segments=8)

        # Brazo y Antebrazo (Piel)
        builder.current_material = "Mat_Humanoid_Skin"
        builder.add_cylinder((arm_x, 0.88, 0.0), (arm_x, 1.15, 0.0), 0.045, 0.050, segments=8)

        # Muñeca y Palma de la mano
        builder.add_box((arm_x, 0.80, 0.01), (0.065, 0.10, 0.07))
        # Dedo pulgar anatómico
        thumb_x = arm_x - sign * 0.045
        builder.add_box((thumb_x, 0.81, 0.03), (0.025, 0.05, 0.03))

    # 4. PIERNAS Y ZAPATOS (Izquierda y Derecha)
    for sign in [-1.0, 1.0]:
        leg_x = sign * 0.105

        # Muslo (Pantalón)
        builder.current_material = "Mat_Humanoid_Pants"
        builder.add_cylinder((leg_x, 0.50, 0.0), (leg_x, 0.85, 0.0), 0.075, 0.085, segments=10)

        # Rodilla anatómica y Pantorrilla
        builder.add_box((leg_x, 0.50, 0.02), (0.13, 0.08, 0.14)) # Relieve de rodilla
        builder.add_cylinder((leg_x, 0.14, 0.0), (leg_x, 0.50, 0.0), 0.065, 0.072, segments=10)

        # Zapatos / Zapatillas deportivas
        builder.current_material = "Mat_Humanoid_Shoes"
        # Empeine y talón
        builder.add_box((leg_x, 0.08, 0.03), (0.12, 0.10, 0.22))
        # Suela de goma blanca
        builder.current_material = "Mat_Humanoid_Sole"
        builder.add_box((leg_x, 0.02, 0.03), (0.125, 0.04, 0.24))

    mtl_path = os.path.splitext(obj_path)[0] + ".mtl"
    generate_humanoid_mtl(mtl_path, shirt_color, hair_color, pants_color)
    builder.export_obj(obj_path, os.path.basename(mtl_path))
    print(f"[Humanoid Generator] Modelo Humanoide guardado en: {obj_path}")


def main():
    # 5 integrantes del equipo de Joserh Kent:
    members = [
        ("humanoid_joserh",  (0.10, 0.78, 0.88), (0.12, 0.08, 0.06), (0.18, 0.22, 0.38)), # Joserh Kent (Líder) - Cyan
        ("humanoid_jean",    (0.95, 0.52, 0.12), (0.22, 0.15, 0.10), (0.20, 0.20, 0.24)), # Jean Pierre - Naranja
        ("humanoid_joaquin", (0.75, 0.25, 0.82), (0.08, 0.08, 0.08), (0.12, 0.12, 0.16)), # Joaquin Charcape - Púrpura
        ("humanoid_alex",    (0.28, 0.86, 0.25), (0.28, 0.18, 0.12), (0.42, 0.38, 0.30)), # Alex Velasquez - Verde lima
        ("humanoid_arnold",  (0.96, 0.82, 0.15), (0.15, 0.10, 0.08), (0.22, 0.28, 0.45)), # Arnold Vasquez - Amarillo oro
        ("humanoid",         (0.45, 0.65, 0.85), (0.15, 0.10, 0.08), (0.20, 0.25, 0.35)), # Base default
    ]

    for filename, shirt, hair, pants in members:
        path = f"assets/models/{filename}.obj"
        build_humanoid_mesh(path, shirt, hair, pants)

if __name__ == "__main__":
    main()
