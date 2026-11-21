"""Architectural cleanup of photo-based details."""
import bpy, math

def run(u):
    # Real aperture beside the director's door, with separated glazing and grille.
    for o in list(u.SCENE.objects):
        if o.name in ['P3_DIRECCION_ESCUELA_MURO_1','P3_DIRECCION_ESCUELA_ZOCALO_1','P3_DIRECCION_ESCUELA_ZOCALO_NEGRO_1'] or o.name.startswith(('DIRECCION_VENTANA_','DIRECCION_REJA')):
            bpy.data.objects.remove(o,do_unlink=True)
    for a,b in [(14.55,16.2),(18.3,31)]:
        x=(a+b)/2
        u.box('P3_DIRECCION_MURO_CORREGIDO',(x,9.125,9.35),(b-a,.25,2.70),'MAT_MURO_CREMA','04',3,'wall')
        u.box('P3_DIRECCION_ZOCALO',(x,9.26,8.56),(b-a,.018,1.12),'MAT_CONCRETO_BEIGE','04',3,'wainscot')
    u.box('P3_DIRECCION_ANTEPECHO',(17.25,9.125,8.475),(2.1,.25,.95),'MAT_CONCRETO_BEIGE','04',3,'wall')
    u.box('P3_DIRECCION_DINTEL_VENTANA',(17.25,9.125,10.525),(2.1,.25,.35),'MAT_MURO_CREMA','04',3,'wall')
    u.window('DIRECCION_VENTANA',(17.25,9.125,9.65),2.1,1.4,0,3)
    for xx in [16.3+i*.235 for i in range(9)]:u.beam('DIRECCION_REJA',(xx,9.29,9),(xx,9.29,10.3),.022,'MAT_METAL_NEGRO','04',3)
    for zz in (9,9.65,10.3):u.beam('DIRECCION_REJA',(16.2,9.29,zz),(18.3,9.29,zz),.022,'MAT_METAL_NEGRO','04',3)
    # Wall carrying the alumni plaques and corridor bench at the entrance.
    u.box('P3_GALERIA_MURO',(14,12.875,9.35),(4,.25,2.7),'MAT_MURO_CREMA','04',3,'wall')
    u.box('P3_GALERIA_ZOCALO',(14,12.74,8.56),(4,.02,1.12),'MAT_CONCRETO_BEIGE','04',3,'wainscot')
    u.window('P3_GALERIA_SOBRELUZ',(14,12.875,11.13),4,.85,0,3)
    u.box('P3_GALERIA_DINTEL',(14,12.875,11.73),(4,.25,.54),'MAT_BLANCO','04',3,'wall')
    if bpy.data.objects.get('P3_GALERIA_BANCA'):bpy.data.objects.remove(bpy.data.objects['P3_GALERIA_BANCA'],do_unlink=True)
    # Ceilings are painted white, not the upper-floor terrazzo finish.
    done=set()
    for o in u.SCENE.objects:
        if o.type!='MESH' or o.get('semantic')!='slab' or o.data in done:continue
        me=o.data;done.add(me)
        if u.MAT['MAT_BLANCO'] not in list(me.materials):me.materials.append(u.MAT['MAT_BLANCO'])
        idx=list(me.materials).index(u.MAT['MAT_BLANCO'])
        for p in me.polygons:
            if p.normal.z<-.5:p.material_index=idx
    # Add photographic features: wall fans with three blades in computing labs.
    for r in u.ROOM_RECORDS:
        if r['floor']!=3 or r['type'] not in ('lab','classroom'):continue
        a,b,y0,y1,z,_=r['bounds_m']
        for x in (a+2.8,b-2):
            for angle in (0,2*math.pi/3,4*math.pi/3):
                blade=u.box('VENTILADOR_ASPA',(x,y0+.085,z+2.65),(.31,.025,.055),'MAT_PISO_GRIS','04',3,'fan')
                blade.rotation_euler.y=angle
    # Interior presentation lights are isolated from the runtime model.
    for x in range(16,85,10):
        d=bpy.data.lights.new('P3_RELLENO_PASILLO','AREA');d.energy=110;d.size=3.0
        o=u.put('P3_RELLENO_PASILLO',d,(x,11,11.5),'00',3,'presentation')
    for r in u.ROOM_RECORDS:
        if r['floor']!=3:continue
        a,b,y0,y1,z,_=r['bounds_m']
        d=bpy.data.lights.new('P3_RELLENO_AULA','AREA');d.energy=240;d.size=4
        u.put('P3_RELLENO_AULA',d,((a+b)/2,(y0+y1)/2,11.5),'00',3,'presentation')
    # Remove duplicate coplanar partition endpoints in Physics.
    seen={}
    for o in list(u.SCENE.objects):
        if not o.name.startswith(('P1_PART_','P2_PART_')):continue
        key=(tuple(round(v,4) for v in o.location),tuple(round(v,4) for v in o.dimensions))
        if key in seen:bpy.data.objects.remove(o,do_unlink=True)
        else:seen[key]=o
    bpy.context.view_layer.update()
    print('Refined office window, gallery, ceilings, fans and presentation lighting.')

def clear_portals(u):
    # Keep a clear access strip behind doors placed beside structural columns.
    for o in list(u.SCENE.objects):
        if o.name.startswith('P3_LAB_B_MODULAR_PC_LATERAL_13.55_0'):
            bpy.data.objects.remove(o,do_unlink=True)
    bpy.context.view_layer.update()

def interior_finishes(u):
    cache={}
    for o in u.COL['01'].objects:
        if o.type!='MESH' or 'MAT_LADRILLO_ROJO' not in [m.name for m in o.data.materials]:continue
        x,y,z=o.location
        direction=None
        if abs(y)<.2:direction=(0,1,0)
        elif abs(y-22)<.2:direction=(0,-1,0)
        elif abs(x)<.2 or abs(x-3)<.2:direction=(1,0,0)
        elif abs(x-86)<.2:direction=(-1,0,0)
        if direction is None:continue
        finish='MAT_CONCRETO_BEIGE' if 'ANTEPECHO' in o.name else 'MAT_MURO_CREMA'
        key=(o.data.name,direction,finish)
        if key not in cache:
            me=o.data.copy();me.materials.append(u.MAT[finish]);idx=len(me.materials)-1
            for p in me.polygons:
                if sum(p.normal[k]*direction[k] for k in range(3))>.9:p.material_index=idx
            cache[key]=me
        o.data=cache[key]
    for o in u.SCENE.objects:
        if o.name.startswith('TERRAZA_NERVIO'):o.location.z-=.018
    print('Cream interior faces and beige window sills applied.')
