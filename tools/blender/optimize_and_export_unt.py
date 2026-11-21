import bpy
import json
import time
from mathutils import Vector
from pathlib import Path

t_start = time.time()
blend_path = Path("assets/models/Facultad_UNT.blend").resolve()
print(f"[Opt-Export] Abriendo {blend_path}...")

scene = bpy.data.scenes.get("UNT_FACULTAD")
if not scene:
    scene = bpy.context.scene
bpy.context.window.scene = scene

# 1. Asegurar que TODAS las puertas estén CERRADAS (rot_z = 0.0)
door_count = 0
doors_meta = []
for o in scene.objects:
    if o.get('semantic') == 'door' or o.name.startswith('DOOR_'):
        if o.type == 'MESH':
            # Si es hoja de puerta (tiene hinge y rotation)
            if 'HOJA' in o.name or 'REJA' in o.name:
                o.rotation_euler.z = 0.0
                door_count += 1

print(f"[Opt-Export] {door_count} hojas de puerta configuradas en estado CERRADO (rot_z = 0.0).")

# Guardar Facultad_UNT.blend con puertas cerradas
bpy.ops.wm.save_mainfile(filepath=str(blend_path))
print(f"[Opt-Export] Archivo {blend_path} guardado con puertas cerradas.")

# 2. Exportar modelo de hoja de puerta reutilizable: assets/models/door_leaf.obj
# Usar DOOR_P3_LAB_C_HOJA_1 como referencia (0.938m de ancho x 2.55m de alto)
ref_door = bpy.data.objects.get('DOOR_P3_LAB_C_HOJA_1')
if ref_door:
    bpy.ops.object.select_all(action='DESELECT')
    ref_door.select_set(True)
    for c in ref_door.children:
        c.select_set(True)
    bpy.context.view_layer.objects.active = ref_door
    
    # Crear copia temporal en el origen de coordenadas para exportar malla limpia
    bpy.ops.object.duplicate()
    dup_door = bpy.context.view_layer.objects.active
    dup_children = list(dup_door.children)
    dup_door.location = Vector((0, 0, 0))
    dup_door.rotation_euler = Vector((0, 0, 0))
    
    # Unir puerta y vidrio temporalmente para tener una sola malla de puerta
    bpy.ops.object.select_all(action='DESELECT')
    dup_door.select_set(True)
    for c in dup_children:
        c.select_set(True)
    bpy.context.view_layer.objects.active = dup_door
    bpy.ops.object.join()
    
    out_door_obj = Path("assets/models/door_leaf.obj").resolve()
    bpy.ops.wm.obj_export(
        filepath=str(out_door_obj),
        export_selected_objects=True,
        forward_axis='NEGATIVE_Z',
        up_axis='Y',
        apply_modifiers=True,
        export_normals=True,
        export_uv=True,
        export_materials=True,
        export_triangulated_mesh=True
    )
    # Eliminar duplicado temporal
    bpy.ops.object.delete()
    print(f"[Opt-Export] Exportada hoja de puerta reusable: {out_door_obj}")

# 3. Preparar mallas estáticas optimizadas (Agrupadas por Colección + Material)
# Creamos una escena temporal de exportación
col_00 = bpy.data.collections.get("00_PRESENTACION")
col_10 = bpy.data.collections.get("10_NAVMESH_TRANSITABLE")

target_cols = [
    '01_FACHADA_EXTERIOR',
    '02_PISO1_FISICA',
    '03_PISO2_FISICA',
    '04_PISO3_INFORMATICA',
    '05_ESCALERAS_RUTAS',
    '08_OBSTACULOS_MOBILIARIO'
]

# Seleccionar todos los objetos estáticos (NO puertas, NO presentación, NO navmesh)
export_objects = []
for cname in target_cols:
    c = bpy.data.collections.get(cname)
    if not c:
        continue
    for o in c.objects:
        if o.type != 'MESH':
            continue
        if o.get('semantic') == 'door' or o.name.startswith('DOOR_'):
            continue
        export_objects.append((cname, o))

print(f"[Opt-Export] Total objetos estáticos a procesar: {len(export_objects)}")

# Crear escena temporal para unificación
temp_scene = bpy.data.scenes.new("TEMP_EXPORT")
bpy.context.window.scene = temp_scene

# Duplicar y agrupar por colección + material
by_col_mat = {}
for cname, o in export_objects:
    new_o = o.copy()
    new_o.data = o.data.copy()
    temp_scene.collection.objects.link(new_o)
    
    # Determinar material principal
    mat_name = o.data.materials[0].name if o.data.materials and o.data.materials[0] else 'DEFAULT'
    key = f"{cname}_{mat_name}"
    by_col_mat.setdefault(key, []).append(new_o)

print(f"[Opt-Export] Agrupados en {len(by_col_mat)} lotes unificados (en vez de {len(export_objects)} objetos individuales).")

# Unir cada lote
unified_objects = []
for key, objs in by_col_mat.items():
    if not objs:
        continue
    bpy.ops.object.select_all(action='DESELECT')
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    if len(objs) > 1:
        bpy.ops.object.join()
    unified = bpy.context.view_layer.objects.active
    unified.name = f"BATCH_{key}"
    unified_objects.append(unified)

print(f"[Opt-Export] Unificación finalizada: {len(unified_objects)} mallas unificadas totales.")

# Seleccionar todas las mallas unificadas para exportación
bpy.ops.object.select_all(action='DESELECT')
for o in unified_objects:
    o.select_set(True)

# 4. Exportar pabellon_informatica_p3.obj y Facultad_UNT.obj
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
print(f"[Opt-Export] Exportado exitosamente modelo optimizado: {out_p3}")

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
print(f"[Opt-Export] Exportado exitosamente modelo optimizado: {out_fac}")

# Limpiar escena temporal
bpy.context.window.scene = scene
bpy.data.scenes.remove(temp_scene)

# 5. Extraer colisionadores AABB limpios para PlayerCollision
# (Las puertas cerradas se gestionan dinámicamente en tiempo de ejecución por DoorSystem)
colliders = []
def get_world_bounds_gl(obj):
    world_verts = [obj.matrix_world @ Vector(v) for v in obj.bound_box]
    gl_verts = [Vector((v.x, v.z, -v.y)) for v in world_verts]
    min_x = min(v.x for v in gl_verts)
    max_x = max(v.x for v in gl_verts)
    min_y = min(v.y for v in gl_verts)
    max_y = max(v.y for v in gl_verts)
    min_z = min(v.z for v in gl_verts)
    max_z = max(v.z for v in gl_verts)
    return [min_x, min_y, min_z], [max_x, max_y, max_z]

for cname in target_cols:
    c = bpy.data.collections.get(cname)
    if not c:
        continue
    for o in c.objects:
        if o.type != 'MESH':
            continue
        name_lower = o.name.lower()
        if 'losa' in name_lower or 'techo' in name_lower or 'piso' in name_lower or 'navmesh' in name_lower or 'tramo' in name_lower or 'descanso' in name_lower or 'peldano' in name_lower:
            continue
        # Excluir puertas de la lista estática (se agregan dinámicamente al estar cerradas)
        if o.get('semantic') == 'door' or o.name.startswith('DOOR_'):
            continue
            
        bmin, bmax = get_world_bounds_gl(o)
        dx = bmax[0] - bmin[0]
        dy = bmax[1] - bmin[1]
        dz = bmax[2] - bmin[2]
        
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

print(f"[Opt-Export] Extraidos {len(colliders)} colisionadores AABB estáticos a {colliders_json_path}")
print(f"[Opt-Export] Proceso completo en {time.time() - t_start:.2f} segundos.")
