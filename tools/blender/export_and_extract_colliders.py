import bpy
import json
from mathutils import Vector
from pathlib import Path

blend_path = Path("assets/models/Facultad_UNT.blend").resolve()
print(f"[Export Script] Abriendo {blend_path}...")

scene = bpy.data.scenes.get("UNT_FACULTAD")
if not scene:
    scene = bpy.context.scene

bpy.context.window.scene = scene

col_00 = bpy.data.collections.get("00_PRESENTACION")
col_10 = bpy.data.collections.get("10_NAVMESH_TRANSITABLE")

# 1. Seleccionar objetos para exportación OBJ
bpy.ops.object.select_all(action='DESELECT')
mesh_count = 0
for o in scene.objects:
    if o.type == 'MESH':
        if col_00 and col_00 in o.users_collection:
            continue
        if col_10 and col_10 in o.users_collection:
            continue
        o.select_set(True)
        mesh_count += 1

print(f"[Export Script] Seleccionados {mesh_count} objetos tipo malla para exportación.")

# 2. Exportar a pabellon_informatica_p3.obj
out_p3 = Path("assets/models/pabellon_informatica_p3.obj").resolve()
bpy.ops.wm.obj_export(
    filepath=str(out_p3),
    export_selected_objects=True,
    forward_axis='NEGATIVE_Z',
    up_axis='Y',
    apply_modifiers=True,
    export_normals=True,
    export_uv=True,
    export_materials=True,
    export_triangulated_mesh=True
)
print(f"[Export Script] Exportado exitosamente: {out_p3}")

# Copiar también a Facultad_UNT.obj
out_fac = Path("assets/models/Facultad_UNT.obj").resolve()
bpy.ops.wm.obj_export(
    filepath=str(out_fac),
    export_selected_objects=True,
    forward_axis='NEGATIVE_Z',
    up_axis='Y',
    apply_modifiers=True,
    export_normals=True,
    export_uv=True,
    export_materials=True,
    export_triangulated_mesh=True
)
print(f"[Export Script] Exportado exitosamente: {out_fac}")

# 3. Extraer colisionadores AABB para PlayerCollision (muros, columnas, estructuras, muebles)
# En Blender: X crec. frente-fondo (0..86), Y crec. ancho (0..22), Z vertical (0..12).
# En OpenGL con -Z forward y Y up:
# x_gl = x_blender
# y_gl = z_blender
# z_gl = -y_blender
colliders = []
def get_world_bounds_gl(obj):
    world_verts = [obj.matrix_world @ Vector(v) for v in obj.bound_box]
    # Convertir a OpenGL
    gl_verts = [Vector((v.x, v.z, -v.y)) for v in world_verts]
    min_x = min(v.x for v in gl_verts)
    max_x = max(v.x for v in gl_verts)
    min_y = min(v.y for v in gl_verts)
    max_y = max(v.y for v in gl_verts)
    min_z = min(v.z for v in gl_verts)
    max_z = max(v.z for v in gl_verts)
    return [min_x, min_y, min_z], [max_x, max_y, max_z]

# Colecciones relevantes para colisión física
target_col_names = [
    '01_FACHADA_EXTERIOR', 
    '02_PISO1_FISICA', 
    '03_PISO2_FISICA', 
    '04_PISO3_INFORMATICA', 
    '05_ESCALERAS_RUTAS', 
    '08_OBSTACULOS_MOBILIARIO'
]

# Recopilar objetos
for cname in target_col_names:
    c = bpy.data.collections.get(cname)
    if not c:
        continue
    for o in c.objects:
        if o.type != 'MESH':
            continue
        # Descartar losas completas y techos (suelos y techos son resueltos por raycast vertical BVH)
        name_lower = o.name.lower()
        if 'losa' in name_lower or 'techo' in name_lower or 'piso' in name_lower or 'navmesh' in name_lower or 'tramo' in name_lower or 'descanso' in name_lower or 'peldano' in name_lower:
            continue
        
        bmin, bmax = get_world_bounds_gl(o)
        dx = bmax[0] - bmin[0]
        dy = bmax[1] - bmin[1]
        dz = bmax[2] - bmin[2]
        
        # Filtrar objetos microscópicos o planos bidimensionales puros
        if dx < 0.05 and dz < 0.05:
            continue
        if dy < 0.05:
            continue
            
        colliders.append({
            "name": o.name,
            "min": [round(bmin[0], 3), round(bmin[1], 3), round(bmin[2], 3)],
            "max": [round(bmax[0], 3), round(bmax[1], 3), round(bmax[2], 3)]
        })

colliders_json_path = Path("assets/data/wall_colliders.json").resolve()
with open(colliders_json_path, 'w', encoding='utf-8') as f:
    f.write('[\n')
    for i, c in enumerate(colliders):
        comma = ',' if i + 1 < len(colliders) else ''
        f.write(f'  {{"name": "{c["name"]}", "min": [{c["min"][0]:.3f}, {c["min"][1]:.3f}, {c["min"][2]:.3f}], "max": [{c["max"][0]:.3f}, {c["max"][1]:.3f}, {c["max"][2]:.3f}]}}{comma}\n')
    f.write(']\n')

print(f"[Export Script] Extraidos {len(colliders)} colisionadores AABB a {colliders_json_path}")
