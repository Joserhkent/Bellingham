import bpy, json, math, bmesh
from mathutils import Vector

def validate(u):
    bpy.context.view_layer.update();bad_scale=[];bad_mesh=[];negative=[];floating=[]
    seen=set();unique_tris=0;instance_tris=0;meshes=0
    for o in u.SCENE.objects:
        if any(abs(s-1)>1e-5 for s in o.scale):bad_scale.append(o.name)
        if o.type!='MESH' or u.COL['00'] in o.users_collection or u.COL['10'] in o.users_collection:continue
        meshes+=1;me=o.data;me.calc_loop_triangles();instance_tris+=len(me.loop_triangles)
        if me not in seen:
            seen.add(me);unique_tris+=len(me.loop_triangles)
            bm=bmesh.new();bm.from_mesh(me)
            if any(f.calc_area()<1e-12 for f in bm.faces):bad_mesh.append(me.name)
            if all(e.is_manifold for e in bm.edges) and bm.calc_volume(signed=True)<-1e-8:negative.append(me.name)
            bm.free()
        if o.get('semantic')=='furniture' and u.COL['08'] in o.users_collection and 'PATA' not in o.name and o.name!='MESA_REUNIONES':
            lo=min((o.matrix_world@Vector(v)).z for v in o.bound_box);z=(o.get('floor',1)-1)*4
            if abs(lo-z)>.015:floating.append([o.name,round(lo-z,4)])
    def bounds(o):
        bb=[o.matrix_world@Vector(v) for v in o.bound_box]
        return [min(v[k] for v in bb) for k in range(3)],[max(v[k] for v in bb) for k in range(3)]
    walls=[(o,bounds(o)) for o in u.SCENE.objects if o.type=='MESH' and o.get('semantic') in ('wall','structure')]
    collisions=[]
    for o in u.COL['08'].objects:
        if o.type!='MESH':continue
        lo,hi=bounds(o)
        for w,(wl,wh) in walls:
            if min(min(hi[k],wh[k])-max(lo[k],wl[k]) for k in range(3))>.025:collisions.append([o.name,w.name])
    report={'scene':u.SCENE.name,'units':'metres','nominal_footprint':[86,22],'floor_elevations':[0,4,8],'roof_elevation':12,
      'objects':len(u.SCENE.objects),'render_mesh_objects':meshes,'unique_render_meshes':len(seen),
      'triangles_unique_meshes':unique_tris,'triangles_all_instances':instance_tris,
      'door_leaves':sum(o.get('semantic')=='door' for o in u.SCENE.objects),
      'non_unit_scale_objects':bad_scale,'degenerate_meshes':bad_mesh,'inward_closed_meshes':negative,
      'floating_furniture':floating,'furniture_wall_AABB_intersections_over_25mm':collisions,
      'navigation':u.NAV_REPORT,
      'limits':['Reference-based reconstruction, room dimensions estimated.',
                'AABB checks do not prove every possible mesh-to-mesh intersection absent.',
                'Navmesh assumes shown open doors and 0.20 m agent radius.',
                'Bridge terminal is not a surveyed route to ground.']}
    u.OUT.joinpath('validation.json').write_text(json.dumps(report,indent=2,ensure_ascii=False),encoding='utf8')
    print(json.dumps(report,ensure_ascii=False))
    return report

def export(u):
    u.COL['10'].hide_viewport=False
    # glTF needs meshes for text. Convert via evaluated data; preserve object names/transforms.
    fonts=[o for o in u.SCENE.objects if o.type=='FONT']
    if fonts:
        bpy.ops.object.select_all(action='DESELECT')
        for o in fonts:o.select_set(True)
        bpy.context.view_layer.objects.active=fonts[0]
        targets=[i.identifier for i in bpy.ops.object.convert.get_rna_type().properties['target'].enum_items]
        bpy.ops.object.convert(target=next(x for x in targets if x=='MESH'))
    u.OUT.joinpath('rooms.json').write_text(json.dumps(u.ROOM_RECORDS,indent=2,ensure_ascii=False),encoding='utf8')
    doors=[]
    for o in u.SCENE.objects:
        if o.get('semantic')=='door':
            doors.append({'name':o.name,'hinge_world_blender':list(o.matrix_world.translation),'local_axis':'Z',
                          'open_rotation_z':o.rotation_euler.z,'parent':o.parent.name if o.parent else None,
                          'portal_id':o.get('portal_id',o.name),'floor':o.get('floor')})
    u.OUT.joinpath('doors.json').write_text(json.dumps(doors,indent=2),encoding='utf8')
    validation=validate(u)
    if validation['non_unit_scale_objects'] or validation['degenerate_meshes'] or validation['inward_closed_meshes']:
        raise RuntimeError('Geometry validation failed; inspect validation.json')
    if not u.NAV_REPORT['connected']:raise RuntimeError('Navigation is disconnected')
    rna=bpy.ops.export_scene.gltf.get_rna_type();formats=[i.identifier for i in rna.properties['export_format'].enum_items]
    if not formats:
        import io_scene_gltf2
        for cls in io_scene_gltf2.ExportGLTF2.__mro__:
            prop=cls.__dict__.get('__annotations__',{}).get('export_format')
            if hasattr(prop,'keywords'):
                items=prop.keywords['items'];items=items(None,bpy.context) if callable(items) else items
                formats=[item[0] for item in items];break
    fmt=next(x for x in formats if x=='GLB')
    bpy.ops.object.select_all(action='DESELECT')
    for o in u.SCENE.objects:
        if u.COL['00'] not in o.users_collection and u.COL['10'] not in o.users_collection:o.select_set(True)
    bpy.ops.export_scene.gltf(filepath=str(u.OUT/'Facultad_UNT.glb'),export_format=fmt,
        use_selection=True,use_active_scene=True,export_extras=True,export_yup=True,export_animations=False,export_cameras=False,export_lights=False)
    bpy.ops.object.select_all(action='DESELECT')
    for o in u.COL['10'].objects:o.select_set(True)
    bpy.ops.export_scene.gltf(filepath=str(u.OUT/'Facultad_UNT_NAV.glb'),export_format=fmt,
        use_selection=True,use_active_scene=True,export_extras=True,export_yup=True,export_animations=False,export_cameras=False,export_lights=False)
    bpy.ops.object.select_all(action='DESELECT')
    # Readme and implementation can be read directly from Blender's text editor.
    for name in ['build_unt.py','refine.py','navigation.py','finalize.py']:
        if bpy.data.texts.get(name):bpy.data.texts.remove(bpy.data.texts[name])
        bpy.data.texts.load(str(u.OUT/name))
    u.COL['10'].hide_viewport=True
    u.SCENE.camera=bpy.data.objects['CAM_01_EXTERIOR']
    u.SCENE.eevee.taa_render_samples=64
    bpy.ops.wm.save_as_mainfile(filepath=str(u.OUT/'Facultad_UNT.blend'),compress=True)
    print('Saved editable blend and two glTF 2.0 binaries.')

def render_view(u,camera,filename,cutaway=False):
    previous=u.SCENE.camera;hidden=[]
    if cutaway:
        for o in u.SCENE.objects:
            if o.type!='MESH' or o.hide_render:continue
            low=min((o.matrix_world@Vector(v)).z for v in o.bound_box)
            if low>11.3:o.hide_render=True;hidden.append(o)
    u.SCENE.camera=bpy.data.objects[camera]
    u.SCENE.render.filepath=str(u.OUT/filename)
    u.SCENE.render.resolution_x=1600;u.SCENE.render.resolution_y=1000
    u.SCENE.eevee.taa_render_samples=64
    try:bpy.ops.render.render(write_still=True)
    finally:
        for o in hidden:o.hide_render=False
        u.SCENE.camera=previous
    print('Rendered',filename)
