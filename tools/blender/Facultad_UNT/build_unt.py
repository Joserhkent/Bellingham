"""UNT faculty reconstruction. Run in Blender Python; all lengths are metres.
Photo-derived typology; internal dimensions and unseen rooms are estimates.
Run phase1() ... phase7() in order. No third-party assets required.
"""
import bpy, math, os, json, random, bmesh
from mathutils import Vector
from pathlib import Path

OUT=Path(__file__).resolve().parent
COLLECTION_NAMES=['01_FACHADA_EXTERIOR','02_PISO1_FISICA','03_PISO2_FISICA',
 '04_PISO3_INFORMATICA','05_ESCALERAS_RUTAS','06_PUERTAS_MOVILES',
 '07_VIDRIOS_TRANSPARENTES','08_OBSTACULOS_MOBILIARIO',
 '09_MARCADORES_LUCES_HAZARDS','10_NAVMESH_TRANSITABLE','00_PRESENTACION']
COL={}; MAT={}; CACHE={}; ROOM_RECORDS=[]; DOORS=[]; OBSTACLES=[]; NAV=[]
PAL={
 'MAT_LADRILLO_ROJO':((.43,.065,.035,1),.88,0),
 'MAT_CONCRETO_BEIGE':((.64,.60,.43,1),.86,0),
 'MAT_CERAMICA_AMARILLA':((.68,.36,.055,1),.27,0),
 'MAT_TERRAZO_PISO':((.48,.47,.42,1),.56,0),
 'MAT_PISO_GRIS':((.32,.35,.36,1),.7,0),
 'MAT_MURO_CREMA':((.83,.81,.68,1),.84,0),
 'MAT_MADERA_PUERTA':((.25,.075,.026,1),.47,0),
 'MAT_METAL_NEGRO':((.025,.032,.038,1),.38,.65),
 'MAT_ALUMINIO':((.55,.61,.64,1),.28,.8),
 'MAT_VIDRIO':((.32,.48,.57,.24),.15,0),
 'MAT_MOBILIARIO_NEGRO':((.035,.044,.05,1),.5,.08),
 'MAT_CARPETA_BLANCA':((.8,.80,.69,1),.5,0),
 'MAT_BLANCO':((.93,.94,.90,1),.72,0),
 'MAT_VERDE_SALIDA':((.012,.25,.09,1),.6,0),
 'MAT_ROJO_EXTINTOR':((.65,.015,.012,1),.36,.15),
 'MAT_PLACA':((.025,.035,.04,1),.38,.3),
 'MAT_DORADO':((.63,.43,.12,1),.35,.5),
 'MAT_PANTALLA':((.035,.075,.10,1),.32,.1),
 'MAT_CORTINA':((.60,.51,.36,1),.9,0),
 'MAT_CESPED':((.17,.25,.11,1),1,0),
 'MAT_NAVMESH':((.05,.6,.8,.5),.8,0),
 'MAT_MURAL':((.25,.015,.02,1),.86,0),
}

def enum_set(obj, prop, value):
    valid=[i.identifier for i in obj.bl_rna.properties[prop].enum_items]
    if value not in valid: raise ValueError((prop,value,valid))
    setattr(obj,prop,value)

def init():
    global SCENE
    if bpy.data.scenes.get('UNT_FACULTAD'):
        raise RuntimeError('Project scene already exists; do not rerun init.')
    SCENE=bpy.data.scenes.new('UNT_FACULTAD')
    bpy.context.window.scene=SCENE
    enum_set(SCENE.unit_settings,'system','METRIC')
    SCENE.unit_settings.scale_length=1
    for n in COLLECTION_NAMES:
        c=bpy.data.collections.new(n); SCENE.collection.children.link(c); COL[n[:2]]=c
    SCENE['project']='UNT | Facultad de Ciencias Físicas y Matemáticas'
    SCENE['dimensions_m']=[86.,22.,12.]
    SCENE['coordinate_system']='Blender Z-up. X front-to-rear; Y right-to-left. Floors Z=0,4,8.'
    SCENE['survey_status']='Conceptual photo-based reconstruction; room sizes and hidden geometry estimated; NOT an as-built survey.'
    for name,(color,rough,metal) in PAL.items():
        m=bpy.data.materials.new(name);m.diffuse_color=color;m.use_nodes=True
        bs=next(n for n in m.node_tree.nodes if n.type=='BSDF_PRINCIPLED')
        bs.inputs['Base Color'].default_value=color
        bs.inputs['Roughness'].default_value=rough;bs.inputs['Metallic'].default_value=metal
        if name=='MAT_VIDRIO':
            bs.inputs['Alpha'].default_value=color[3]
            # Alpha blend survives glTF without requiring transmission extensions.
            if hasattr(m,'surface_render_method'):
                opts=[i.identifier for i in m.bl_rna.properties['surface_render_method'].enum_items]
                enum_set(m,'surface_render_method',next((i for i in opts if 'DITHER' in i),opts[0]))
        if name in ('MAT_LADRILLO_ROJO','MAT_TERRAZO_PISO','MAT_CERAMICA_AMARILLA'):
            path=OUT/'textures'/(name+'.png')
            tex=m.node_tree.nodes.new('ShaderNodeTexImage');tex.image=bpy.data.images.load(str(path));tex.image.pack()
            m.node_tree.links.new(tex.outputs['Color'],bs.inputs['Base Color'])
        MAT[name]=m
    SCENE.world=bpy.data.worlds.new('UNT_CIELO');SCENE.world.use_nodes=True
    bg=next(n for n in SCENE.world.node_tree.nodes if n.type=='BACKGROUND')
    bg.inputs['Color'].default_value=(.67,.76,.86,1);bg.inputs['Strength'].default_value=.45

def part_box(parts,center,size,material):
    parts.append((tuple(center),tuple(size),material))

def mesh_parts(name,parts):
    verts=[];faces=[];indices=[];mats=[]
    pattern=[(0,3,2,1),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)]
    for c,d,m in parts:
        if m not in mats:mats.append(m)
        x,y,z=c;a,b,h=[v/2 for v in d];n=len(verts)
        verts.extend([(x-a,y-b,z-h),(x+a,y-b,z-h),(x+a,y+b,z-h),(x-a,y+b,z-h),
                      (x-a,y-b,z+h),(x+a,y-b,z+h),(x+a,y+b,z+h),(x-a,y+b,z+h)])
        faces.extend([tuple(n+i for i in f) for f in pattern]);indices.extend([mats.index(m)]*6)
    mesh=bpy.data.meshes.new(name);mesh.from_pydata(verts,[],faces);mesh.update()
    for m in mats:mesh.materials.append(MAT[m])
    for p,i in zip(mesh.polygons,indices):p.material_index=i
    uv=mesh.uv_layers.new(name='UVMap')
    for p in mesh.polygons:
        n=p.normal;mat=mats[p.material_index]
        sx,sy=(1.12,.6) if mat=='MAT_LADRILLO_ROJO' else (1.,1.)
        for li in p.loop_indices:
            v=mesh.vertices[mesh.loops[li].vertex_index].co
            a,b=(v.x,v.y) if abs(n.z)>.5 else ((v.x,v.z) if abs(n.y)>.5 else (v.y,v.z))
            uv.data[li].uv=(a/sx,b/sy)
    return mesh

def put(name,mesh,loc,col,floor=None,kind=None,rz=0):
    o=bpy.data.objects.new(name,mesh);COL[col].objects.link(o);o.location=loc;o.rotation_euler.z=rz
    if floor is not None:o['floor']=floor
    if kind:o['semantic']=kind
    return o

def box(name,loc,dims,mat='MAT_MURO_CREMA',col='01',floor=None,kind='structure',rz=0):
    dims=tuple(round(float(d),6) for d in dims)
    if min(dims)<=0: raise ValueError((name,dims))
    key=(dims,mat)
    if key not in CACHE:CACHE[key]=mesh_parts('MESH_'+mat+'_'+str(dims),[((0,0,0),dims,mat)])
    return put(name,CACHE[key],loc,col,floor,kind,rz)

def empty(name,loc,kind,floor=None,**props):
    o=put(name,None,loc,'09',floor,kind);o.empty_display_size=.3
    for k,v in props.items():o[k]=v
    return o

def text(name,body,loc,size=.18,mat='MAT_BLANCO',col='04',rot=(math.pi/2,0,0),floor=None):
    cu=bpy.data.curves.new(name+'_FONT','FONT');cu.body=body;cu.size=size;cu.extrude=.0007;cu.resolution_u=2
    enum_set(cu,'align_x','CENTER');enum_set(cu,'align_y','CENTER')
    o=put(name,cu,loc,col,floor,'sign_text');o.rotation_euler=rot;cu.materials.append(MAT[mat])
    return o

def sign_y(name,label,x,y,z,width=1.6,side=1,floor=3,col='04',mat='MAT_PLACA'):
    box(name,(x,y,z),(width,.045,.34),mat,col,floor,'sign')
    # side=+1: face toward -Y; side=-1: face toward +Y.
    text(name+'_TXT',label,(x,y-.027*side,z),min(.17,width/max(6,len(label))*.95),
         col=col,rot=(math.pi/2,0,0 if side==1 else math.pi),floor=floor)

def beam(name,a,b,width=.05,mat='MAT_METAL_NEGRO',col='05',floor=None):
    a=Vector(a);b=Vector(b);v=b-a
    o=box(name,(a+b)/2,(width,width,v.length),mat,col,floor,'railing')
    o.rotation_euler=v.to_track_quat('Z','Y').to_euler();return o

def slab_rect(name,x0,x1,y0,y1,z,thick=.25,col='01',floor=None):
    return box(name,((x0+x1)/2,(y0+y1)/2,z-thick/2),(x1-x0,y1-y0,thick),
               'MAT_TERRAZO_PISO' if floor==3 else 'MAT_PISO_GRIS',col,floor,'slab')

def slab_with_holes(z,floor,roof=False):
    # Exact rectangular openings: no floor through either stair flight/landing.
    xs=[0,2,7.2,12,76,81.2,86];ys=[0,9.25,14,18.6,22]
    holes=[(2,7.2,14,18.6),(76,81.2,14,18.6)] if z in (4,8) else []
    for a,b in zip(xs,xs[1:]):
        for c,d in zip(ys,ys[1:]):
            mx=(a+b)/2;my=(c+d)/2
            if any(h[0]<mx<h[1] and h[2]<my<h[3] for h in holes):continue
            if roof and a<12 and c>=9.25:continue
            # Right-hand block is set back 3 m from the frontal plane.
            aa=max(a,3) if d<=9.25 else a
            if aa>=b:continue
            slab_rect(f'P{floor}_LOSA_{a}_{c}',aa,b,c,d,z,col='01' if roof else f'{floor+1:02}',floor=floor)

def phase1():
    init()
    for f,z in [(1,0),(2,4),(3,8)]:slab_with_holes(z,f)
    slab_with_holes(12,3,True)
    # Column grid follows photos; interior columns stay against corridor walls.
    for x in [12,24,36,48,60,72,85.75]:
        for y in [.25,9.1,12.9,21.75]:
            box(f'COL_{x}_{y}',(x,y,6),(.35,.35,12),'MAT_CONCRETO_BEIGE')
    for f in (1,2,3):
        z=(f-1)*4
        for x in [12,24,36,48,60,72,85.75]:
            box(f'P{f}_VIGA_{x}',(x,11,z+3.55),(.32,21.5,.4),'MAT_BLANCO',f'{f+1:02}',f)
    slab_rect('PUENTE_P2_TABLERO',41,45,-14,0,4,.30,'05',2)
    for x in (41.1,44.9):
        box('PUENTE_PARAPETO',(x,-7,4.5),(.2,14,1),'MAT_CONCRETO_BEIGE','05',2)
        for yy in (-12,-3):box('PUENTE_PILAR',(x,yy,1.85),(.3,.4,3.7),'MAT_CONCRETO_BEIGE','05',1)
    # Front terrace light roof reaches the specified overall 12 m.
    box('TERRAZA_CUBIERTA',(6,15.6,11.91),(12,12.8,.16),'MAT_ALUMINIO','01',3,'canopy')
    for x in (0.15,6,11.85):
        for y in (9.4,21.85):
            box('TERRAZA_POSTE',(x,y,9.9),(.09,.09,3.8),'MAT_METAL_NEGRO','01',3)
        beam('TERRAZA_CORREA',(x,9.3,11.78),(x,22,11.78),.10,'MAT_METAL_NEGRO','01',3)
    for y in [9.3+i*.65 for i in range(20)]:
        beam('TERRAZA_NERVIO',(0,y,11.99),(12,y,11.99),.018,'MAT_METAL_NEGRO','01',3)
    print('Phase 1 complete',len(SCENE.objects))

def window(name,loc,w=3.2,h=2.15,orientation=0,floor=1):
    key=('window',w,h)
    if key not in CACHE:
        parts=[]
        for xx in (-w/2,0,w/2):part_box(parts,(xx,0,0),(.055,.10,h),'MAT_ALUMINIO')
        for zz in (-h/2,h/2,h*.22):part_box(parts,(0,0,zz),(w,.10,.055),'MAT_ALUMINIO')
        CACHE[key]=mesh_parts('MOD_VENTANA_ALUMINIO',parts)
    put(name+'_MARCO',CACHE[key],loc,'01',floor,'window_frame',orientation)
    box(name+'_VIDRIO',loc,(w-.07,.018,h-.07),'MAT_VIDRIO','07',floor,'glass',orientation)

def side_wall(y,f):
    z=(f-1)*4
    # Real apertures: sill + lintel + discrete piers, no wall behind the glazing.
    opening=(40.8,45.2) if f in (1,2) else None
    start=3 if y==0 else 0
    breaks=[start,12,18,24,30,36,40.8,45.2,51,57,63,69,75,81,86]
    for i,(a,b) in enumerate(zip(breaks,breaks[1:])):
        if opening and a==opening[0] and b==opening[1]:
            box(f'P{f}_PORTAL_LATERAL_{y}',((a+b)/2,y,z+3.5),(b-a,.25,1),'MAT_CONCRETO_BEIGE','01',f)
            continue
        if f==3 and y==22 and b<=12:continue
        if y==22 and b<=12:
            box(f'P{f}_BLOC_FRONTAL_AVEUGLE',((a+b)/2,y,z+2),(b-a,.25,4),'MAT_LADRILLO_ROJO','01',f)
            continue
        ww=min(3.4,b-a-1.2);cx=(a+b)/2
        box(f'P{f}_ANTEPECHO_{y}_{i}',(cx,y,z+.55),(b-a,.25,1.1),'MAT_LADRILLO_ROJO','01',f)
        box(f'P{f}_DINTEL_{y}_{i}',(cx,y,z+3.68),(b-a,.25,.64),'MAT_CONCRETO_BEIGE','01',f)
        pier=(b-a-ww)/2
        for px in (a+pier/2,b-pier/2):box(f'P{f}_MACHON_{y}_{i}',(px,y,z+2.23),(pier,.25,2.26),'MAT_LADRILLO_ROJO','01',f)
        window(f'P{f}_VENTANA_{y}_{i}',(cx,y,z+2.23),ww,2.26,0,f)
    # Bands follow actual floor lines.
    for zz in (z+.08,z+3.9):
        if opening and zz==z+.08:
            for a,b in [(start,40.8),(45.2,86)]:box('BANDA_BEIGE',((a+b)/2,y,zz),(b-a,.29,.16),'MAT_CONCRETO_BEIGE','01',f)
        else:box('BANDA_BEIGE',((start+86)/2,y,zz),(86-start,.29,.16),'MAT_CONCRETO_BEIGE','01',f)

def phase2():
    for f in (1,2,3):
        for y in (0,22):side_wall(y,f)
        z=(f-1)*4
        # Projecting left frontal block, only two enclosed storeys.
        if f<3:
            box(f'P{f}_FACHADA_FRONTAL_IZQ',(0,17.4,z+2),(.25,9.2,4),'MAT_LADRILLO_ROJO','01',f)
            box(f'P{f}_FRENTE_BANDA',( -.02,17.4,z+3.75),(.3,9.2,.50),'MAT_CONCRETO_BEIGE','01',f)
        # Set-back 3-storey right wing, with real window apertures.
        box(f'P{f}_FRENTE_DER_ANTEPECHO',(3,4.5,z+.55),(.25,9,1.1),'MAT_LADRILLO_ROJO','01',f)
        box(f'P{f}_FRENTE_DER_DINTEL',(3,4.5,z+3.7),(.25,9,.6),'MAT_CONCRETO_BEIGE','01',f)
        for yy in (.65,4.5,8.35):box(f'P{f}_FRENTE_DER_MACHON',(3,yy,z+2.25),(.25,1.3,2.3),'MAT_LADRILLO_ROJO','01',f)
        for yy in (2.55,6.45):window(f'P{f}_FRENTE_VENTANA_{yy}',(3,yy,z+2.25),2.5,2.3,math.pi/2,f)
        # Rear wall leaves the longitudinal exit open at ground level.
        for yy,dy in [(4.6,9.2),(17.4,9.2)]:box(f'P{f}_TESTERO',(86,yy,z+2),(.25,dy,4),'MAT_LADRILLO_ROJO','01',f)
        box(f'P{f}_TESTERO_DINTEL',(86,11,z+3.5),(.25,3.6,1),'MAT_CONCRETO_BEIGE','01',f)
        if f>1:window(f'P{f}_VENTANA_POSTERIOR',(86,11,z+1.5),3.5,3,math.pi/2,f)
    # Visible terrace edge parapets and horizontal black railings.
    box('TERRAZA_PARAPETO_FRONTAL',(0,15.7,8.40),(.22,12.6,.8),'MAT_CONCRETO_BEIGE','01',3)
    box('TERRAZA_PARAPETO_IZQUIERDO',(6,22,8.40),(12,.22,.8),'MAT_CONCRETO_BEIGE','01',3)
    for zz in (8.9,9.45):
        beam('TERRAZA_BARANDA',(0,9.4,zz),(0,22,zz),.055,'MAT_METAL_NEGRO','01',3)
        beam('TERRAZA_BARANDA',(0,22,zz),(12,22,zz),.055,'MAT_METAL_NEGRO','01',3)
    for yy in [9.4+i*2.1 for i in range(7)]:beam('TERRAZA_PASAMANOS_POSTE',(0,yy,8.8),(0,yy,9.5),.04,'MAT_METAL_NEGRO','01',3)
    # Set-back ground-floor awning, narrow raised sidewalk and perimeter pavement.
    box('COBERTIZO_P1_TECHO',(1.4,4.6,3.08),(3.3,9.1,.10),'MAT_METAL_NEGRO','01',1,'canopy')
    for y in (.3,4.6,8.9):
        beam('COBERTIZO_P1_POSTE',(-.15,y,0),(-.15,y,3.08),.075,'MAT_METAL_NEGRO','01',1)
        beam('COBERTIZO_P1_VIGA',(-.15,y,3.03),(3,y,3.03),.08,'MAT_METAL_NEGRO','01',1)
    for a,b,c,d in [(-4,0,-3,25),(0,86,-2.5,-.2),(0,86,22.2,24.5),(86.2,89,-2.5,24.5),(0,3,0,9.25)]:
        slab_rect('VEREDA',a,b,c,d,-.03,.15,'01',1)
    # Building identification follows the photo's dark fascia.
    box('LETRERO_INFORMATICA',(0,15.9,10.65),(.08,10.6,.82),'MAT_PLACA','01',3,'sign')
    text('LETRERO_INFORMATICA_TXT','ESCUELA PROFESIONAL DE INFORMATICA - UNT',(-.046,15.9,10.65),.25,'MAT_BLANCO','01',(math.pi/2,0,-math.pi/2),3)
    box('BANNER_FISICA',( -.16,19.65,5.35),(.03,2.0,4.0),'MAT_PANTALLA','01',2,'sign')
    text('BANNER_FISICA_TXT','FISICA\nUNT\nCIENCIA',(-.18,19.65,5.35),.36,'MAT_DORADO','01',(math.pi/2,0,-math.pi/2),2)
    for x in (29.4,62.8):
        box('DUCTO_VERTICAL',(x,-.23,6),(.18,.26,12),'MAT_ALUMINIO','01')
    for f in (1,2,3):
        for x in (21,54,72):
            box('AIRE_ACONDICIONADO',(x,-.48,(f-1)*4+1.25),(.85,.6,.58),'MAT_BLANCO','01',f,'hvac')
            box('AC_REJILLA',(x,-.79,(f-1)*4+1.25),(.62,.015,.40),'MAT_ALUMINIO','01',f,'hvac')
    print('Phase 2 complete',len(SCENE.objects))

def stair_flight(name,xstart,y0,zbase,direction,floor):
    t=.3;r=1/6;L=3.6;w=2.1
    profile=[(0,0)]
    for i in range(12):profile.extend([(i*t,(i+1)*r),((i+1)*t,(i+1)*r)])
    profile.extend([(L,2-.20),(0,-.20)])
    n=len(profile);vs=[(xstart+direction*x,y,zbase+z) for y in (y0,y0+w) for x,z in profile]
    fs=[tuple(range(n-1,-1,-1)),tuple(range(n,2*n))]
    fs.extend([(i,(i+1)%n,(i+1)%n+n,i+n) for i in range(n)])
    me=bpy.data.meshes.new(name);me.from_pydata(vs,[],fs);me.materials.append(MAT['MAT_TERRAZO_PISO']);me.update()
    bm=bmesh.new();bm.from_mesh(me);bmesh.ops.recalc_face_normals(bm,faces=bm.faces);bm.to_mesh(me);bm.free()
    put(name,me,(0,0,0),'05',floor,'stairs')
    for side in (y0+.07,y0+w-.07):
        for i in range(0,13,3):
            xx=xstart+direction*i*t;zz=zbase+i*r
            beam(name+'_BARROTE',(xx,side,zz+.10),(xx,side,zz+1.0),.035,'MAT_METAL_NEGRO','05',floor)
        beam(name+'_PASAMANOS',(xstart,side,zbase+1),(xstart+direction*L,side,zbase+3),.065,'MAT_MADERA_PUERTA','05',floor)
    return me

def stairs(sx,label):
    for f in (1,2):
        z=(f-1)*4
        stair_flight(f'{label}_P{f}_TRAMO_1',sx+5.2,14,z,-1,f)
        stair_flight(f'{label}_P{f}_TRAMO_2',sx+1.6,16.5,z+2,1,f)
        slab_rect(f'{label}_P{f}_DESCANSO',sx,sx+1.6,14,18.6,z+2,.20,'05',f)
        beam(label+'_DESCANSO_PASAMANOS',(sx+.12,14.1,z+3),(sx+.12,18.5,z+3),.065,'MAT_MADERA_PUERTA','05',f)
    for f in (1,2,3):
        z=(f-1)*4;mat='MAT_CERAMICA_AMARILLA' if label=='ESC_PRINCIPAL' else 'MAT_MURO_CREMA'
        box(label+'_MURO_EXT',(sx-.1,16.3,z+2),(.20,4.8,4),mat,'05',f)
        box(label+'_MURO_FONDO',(sx+3.6,18.7,z+2),(7.4,.2,4),mat,'05',f)
        # Entrance opening between sx+5.35 and sx+6.95, clear width 1.6 m.
        box(label+'_MURO_ENTRADA',(sx+2.625,13.9,z+2),(5.45,.20,4),mat,'05',f)
        box(label+'_PILAR_ENTRADA',(sx+7.125,13.9,z+2),(.35,.20,4),mat,'05',f)
        box(label+'_DINTEL_ENTRADA',(sx+6.15,13.9,z+3.45),(1.6,.20,1.1),mat,'05',f)
        box(label+'_MURO_COSTADO',(sx+7.3,16.3,z+2),(.20,4.8,4),mat,'05',f)
        sign_y(f'SIGN_{label}_P{f}',f'{f}° PISO',sx+6.15,13.78,z+3.05,1.1,1,f,'05', 'MAT_PANTALLA')
        # Front-facing yellow surfaces stop at the actual stair portal.
        empty(f'LIGHT_EMERG_{label}_P{f}',(sx+6.15,13.7,z+2.8),'emergency_light',f)
        box('LUMINARIA_EMERGENCIA',(sx+5.2,13.76,z+2.75),(.40,.10,.18),'MAT_BLANCO','05',f,'emergency_light')
        empty(f'HAZARD_FIRE_{label}_P{f}',(sx+6.2,15.0,z+.5),'hazard_anchor',f,active=False)
    slab_rect(label+'_TECHO',sx-.2,sx+7.4,13.8,18.8,12,.18,'05',3)

def phase3():
    stairs(2,'ESC_PRINCIPAL');stairs(76,'ESC_POSTERIOR')
    print('Phase 3 complete',len(SCENE.objects))

def door_leaf(name,hinge,width,floor,angle=0,glass=False,direction=1):
    # Mesh offset from object origin means origin is exactly the hinge axis.
    h=2.55;th=.055;parts=[];w=width;sgn=direction
    frame='MAT_ALUMINIO' if glass else 'MAT_MADERA_PUERTA'
    if glass:
        for x in (.04,w-.04):part_box(parts,(sgn*x,0,h/2),(.08,th,h),frame)
        for z in (.06,1.05,h-.04):part_box(parts,(sgn*w/2,0,z),(w,th,.08),frame)
    else:
        # Split timber panel around a narrow rectangular vision panel.
        part_box(parts,(sgn*w/2,0,.68),(w,th,1.36),frame)
        part_box(parts,(sgn*w/2,0,2.23),(w,th,.64),frame)
        side=(w-.19)/2
        for x in (side/2,w-side/2):part_box(parts,(sgn*x,0,1.635),(side,th,.55),frame)
        for x in [w*(i+1)/6 for i in range(5)]:
            part_box(parts,(sgn*x,-.031,.68),(.012,.012,1.3),'MAT_CONCRETO_BEIGE')
    part_box(parts,(sgn*(w-.12),-.07,1.02),(.035,.08,.19),'MAT_ALUMINIO')
    key=('door',round(w,4),glass,sgn)
    if key not in CACHE:CACHE[key]=mesh_parts('MOD_PUERTA',parts)
    o=put(name,CACHE[key],hinge,'06',floor,'door',angle)
    o['hinge_axis_blender']='Z';o['closed_angle_rad']=0.;o['open_angle_rad']=angle;o['clear_width_m']=w
    o['dynamic_obstacle']=True;o['leaf_direction']=sgn
    pane=box(name+'_VIDRIO',(0,0,0),((w-.16) if glass else .18,.012,2.34 if glass else .53),'MAT_VIDRIO','07',floor,'glass')
    pane.parent=o;pane.location=(sgn*w/2,0,1.29 if glass else 1.635)
    DOORS.append(o)
    return o

def portal_y(name,x,y,z,width,floor,side=1,double=True,glass=False,col=None):
    col=col or f'{floor+1:02}'
    for xx in (x-width/2-.04,x+width/2+.04):box(name+'_JAMBA',(xx,y,z+1.75),(.08,.12,3.5),'MAT_MADERA_PUERTA' if not glass else 'MAT_ALUMINIO',col,floor)
    box(name+'_TRAVESANO',(x,y,z+2.59),(width,.12,.08),'MAT_ALUMINIO',col,floor)
    window(name+'_SOBRELUZ',(x,y,z+3.06),width,.84,0,floor)
    # Leaves open into the room so the main corridor remains unobstructed.
    if double:
        for i,sgn in enumerate((1,-1)):
            o=door_leaf(name+f'_HOJA_{i+1}',(x-sgn*width/2,y,z),width/2-.012,floor,side*sgn*math.radians(86),glass,sgn)
            o['portal_id']=name
    else:
        o=door_leaf(name+'_HOJA',(x-width/2,y,z),width-.015,floor,side*math.radians(88),glass,1);o['portal_id']=name

def corridor_wall(room,floor):
    a,b,side,key,label,kind=room;z=(floor-1)*4;y=12.875 if side==1 else 9.125;col=f'{floor+1:02}'
    # Place matching faculty-room doors opposite one another.
    dc=39 if key in ('SALA_PROFESORES','INFO_2') else a+2.0
    if dc>b-1.3:dc=(a+b)/2
    width=1.1 if kind=='office' else 1.9
    if any(abs(dc-c)<.4 for c in (12,24,36,48,60,72,85.75)):dc+=1.6
    spans=[(a,dc-width/2),(dc+width/2,b)]
    for k,(l,r) in enumerate(spans):
        if r-l<.01:continue
        cx=(l+r)/2
        box(f'P{floor}_{key}_MURO_{k}',(cx,y,z+1.35),(r-l,.25,2.70),'MAT_MURO_CREMA',col,floor,'wall')
        box(f'P{floor}_{key}_ZOCALO_{k}',(cx,y-side*.13,z+.56),(r-l,.018,1.12),'MAT_CONCRETO_BEIGE',col,floor,'wainscot')
        box(f'P{floor}_{key}_ZOCALO_NEGRO_{k}',(cx,y-side*.142,z+.06),(r-l,.025,.12),'MAT_PISO_GRIS',col,floor,'baseboard')
        if r-l>.2:window(f'P{floor}_{key}_SOBRELUZ_{k}',(cx,y,z+3.13),r-l,.85,0,floor)
    box(f'P{floor}_{key}_DINTEL',( (a+b)/2,y,z+3.73),(b-a,.25,.54),'MAT_BLANCO',col,floor,'wall')
    portal_y(f'DOOR_P{floor}_{key}',dc,y,z,width,floor,side,kind!='office',False,col)
    sign_y(f'SIGN_P{floor}_{key}',label,dc,y-side*.15,z+2.75,max(1.1,min(3,len(label)*.10)),side,floor,col)
    y0,y1=(13,21.75) if side==1 else (.25,9)
    ROOM_RECORDS.append({'id':f'P{floor}_{key}','name':label,'floor':floor,'type':kind,'bounds_m':[a,b,y0,y1,z,z+3.75],
                         'door':[dc,y,z],'door_width':width,'side':side,'estimated':True})
    return dc

P3_LEFT=[(12,16,1,'GALERIA','GALERIA DE EGRESADOS','lounge'),
 (16,29,1,'LAB_C','LAB C','lab'),(29,35,1,'DEP_ACADEMICO','DEPARTAMENTO ACADEMICO','office'),
 (35,43,1,'SALA_PROFESORES','SALA DE PROFESORES','office'),(43,58,1,'LAB_A','LAB A','lab'),
 (58,74,1,'LAB_B_MODULAR','LAB B / MODULAR','lab')]
P3_RIGHT=[(12,31,-1,'DIRECCION_ESCUELA','DIRECCION DE ESCUELA','office'),
 (31,43,-1,'INFO_2','INFO 2','classroom'),(43,57,-1,'INFO_3','INFO 3','classroom'),
 (57,73,-1,'AULA_INFO_5','AULA INFO 5','classroom'),(73,86,-1,'AULA_INFO_6','AULA INFO 6 / MODULAR','classroom')]

def partition_x(name,x,y0,y1,z,floor):
    box(name,(x,(y0+y1)/2,z+1.88),(.20,y1-y0,3.75),'MAT_MURO_CREMA',f'{floor+1:02}',floor,'wall')

def phase4():
    # Left-side first bay is open gallery, then exact requested sequence.
    for r in P3_LEFT+P3_RIGHT:
        if r[5]!='lounge':corridor_wall(r,3)
    for side,rooms in [(1,P3_LEFT),(-1,P3_RIGHT)]:
        y0,y1=(13,21.75) if side==1 else (.25,9)
        for x in sorted(set([r[0] for r in rooms]+[rooms[-1][1]])):
            partition_x('P3_TABIQUE',x,y0,y1,8,3)
    # Office suite has communicating spaces without changing the door order.
    for x in (20,25.5):
        partition_x('P3_DIRECCION_SUBDIVISION',x,.25,6.5,8,3)
        box('P3_DIRECCION_DINTEL_INTERNO',(x,7.75,11.4),(.2,2.5,.7),'MAT_MURO_CREMA','04',3)
    # Entrance facade on the terrace: glazing across the 3.5 m corridor.
    for yy in (9.3,12.7):box('P3_INGRESO_JAMBA',(12,yy,9.75),(.12,.10,3.5),'MAT_ALUMINIO','04',3)
    box('P3_INGRESO_DINTEL',(12,11,11.65),(.25,3.5,.7),'MAT_CONCRETO_BEIGE','04',3)
    # Door frames/panes are generated along local X, then rotated to the frontal plane.
    before=set(SCENE.objects)
    portal_y('DOOR_P3_INGRESO',0,0,0,3.3,3,1,True,True,'04')
    made=set(SCENE.objects)-before
    pivot=bpy.data.objects.new('P3_INGRESO_FRAME',None);COL['04'].objects.link(pivot);pivot.location=(12,11,8);pivot.rotation_euler.z=math.pi/2
    for o in made:
        if o.parent is None:o.parent=pivot
    # Entrance office grille observed in the photographs.
    box('DIRECCION_VENTANA_MARCO',(14.3,9.0,9.65),(2.1,.08,1.4),'MAT_METAL_NEGRO','04',3,'window_frame')
    box('DIRECCION_VENTANA_VIDRIO',(14.3,9.08,9.65),(1.96,.018,1.26),'MAT_VIDRIO','07',3,'glass')
    for xx in [13.4+i*.24 for i in range(9)]:beam('DIRECCION_REJA',(xx,9.2,9),(xx,9.2,10.3),.021,'MAT_METAL_NEGRO','04',3)
    for xx in (13.3,14.4,15.5,23.5,30.5,33,46.5,48):
        y=12.72
        box('PLACA_EGRESADOS',(xx,y,9.75),(.68,.055,.86),'MAT_PLACA','04',3,'plaque')
        text('PLACA_EGRESADOS_TXT','PROMOCION\nINFORMATICA\nUNT',(xx,y-.035,9.75),.08,'MAT_DORADO','04',floor=3)
    box('MURAL_INFORMATICA',(41.7,12.70,9.72),(1.9,.09,1.2),'MAT_MURAL','04',3,'notice_board')
    text('MURAL_TITULO','INFORMATICA',(41.7,12.64,10.15),.14,'MAT_DORADO','04',floor=3)
    for xx,zz in [(41.1,9.8),(41.7,9.75),(42.3,9.8),(41.35,9.35),(42.05,9.35)]:box('MURAL_AVISO',(xx,12.64,zz),(.38,.008,.31),'MAT_BLANCO','04',3,'notice')
    print('Phase 4 architecture complete',len(SCENE.objects))

def phase5():
    for f in (1,2):
        z=(f-1)*4
        for side in (-1,1):
            spans=[(12,26),(26,40),(46,60),(60,74)]
            if side==-1:spans=[(3,12)]+spans+[(74,86)]
            for i,(a,b) in enumerate(spans):
                islab=f==1 and side==1 and a==46
                key='LAB_D_ELECTRONICA' if islab else f'FISICA_{"IZQ" if side==1 else "DER"}_{i+1}'
                label='LAB D ELECTRONICA' if islab else f'FISICA / AULA {i+1}{" A" if side==1 else " B"}'
                corridor_wall((a,b,side,key,label,'physics_lab' if islab else 'classroom'),f)
                y0,y1=(13,21.75) if side==1 else (.25,9)
                for x in (a,b):
                    if not any(o.name.startswith(f'P{f}_PART_{side}_{x}') for o in SCENE.objects):partition_x(f'P{f}_PART_{side}_{x}',x,y0,y1,z,f)
        # 6 m transverse hall, open to both side exits and bridge on P2.
        for y in (0,22):
            before=set(SCENE.objects)
            portal_y(f'DOOR_P{f}_HALL_{y}',43,y,z,3.5,f,1 if y==0 else -1,True,True)
            sign_y(f'SIGN_P{f}_HALL_{y}','SALIDA' if f==1 else ('PUENTE / SALIDA' if y==0 else 'HALL PISO 2'),43,y+(.17 if y==0 else -.17),z+3.15,2,-1 if y==0 else 1,f,f'{f+1:02}','MAT_VERDE_SALIDA')
        # Timber/glass divider edges frame, but never obstruct, the hall route.
        for yy in (8.6,13.4):
            for xx in (40.15,45.85):
                box(f'P{f}_MAMPARA_HALL_POSTE',(xx,yy,z+1.7),(.09,.09,3.4),'MAT_MADERA_PUERTA',f'{f+1:02}',f)
                box(f'P{f}_MAMPARA_HALL_PANEL',(xx,yy,z+.55),(.09,1.0,1.1),'MAT_MADERA_PUERTA',f'{f+1:02}',f)
                box(f'P{f}_MAMPARA_HALL_VIDRIO',(xx,yy,z+2.1),(.018,1.,1.9),'MAT_VIDRIO','07',f,'glass')
        box(f'P{f}_TABLERO_ELECTRICO',(45.85,7.0,z+1.4),(.12,1.0,1.3),'MAT_PISO_GRIS',f'{f+1:02}',f,'electrical_panel')
        empty(f'HAZARD_FIRE_P{f}_ELECTRICO',(45.5,7,z+1),'hazard_anchor',f,active=False)
        for x0,x1 in [(12,40),(46,85)]:box(f'P{f}_BANDEJA_CABLEADO',((x0+x1)/2,12.45,z+3.4),(x1-x0,.15,.08),'MAT_METAL_NEGRO',f'{f+1:02}',f,'cable_tray')
    print('Phase 5 architecture complete',len(SCENE.objects))

def furniture_mesh(kind):
    if ('furniture',kind) in CACHE:return CACHE['furniture',kind]
    p=[]
    def b(c,d,m='MAT_METAL_NEGRO'):part_box(p,c,d,m)
    if kind=='carpeta':
        b((-.18,0,.745),(.55,.70,.04),'MAT_CARPETA_BLANCA')
        for x in (-.39,.03):
            for y in (-.28,.28):b((x,y,.36),(.028,.028,.72))
        b((.39,0,.44),(.4,.40,.05),'MAT_MOBILIARIO_NEGRO')
        b((.58,0,.67),(.045,.40,.40),'MAT_MOBILIARIO_NEGRO')
        for x in (.23,.55):
            for y in (-.17,.17):b((x,y,.22),(.026,.026,.44))
    elif kind=='pc':
        b((0,0,.75),(.68,1.12,.05),'MAT_MOBILIARIO_NEGRO')
        for x in (-.28,.28):
            for y in (-.48,.48):b((x,y,.36),(.035,.035,.72))
        b((-.18,0,1.09),(.045,.53,.34),'MAT_MOBILIARIO_NEGRO')
        b((-.153,0,1.09),(.008,.48,.28),'MAT_PANTALLA')
        b((-.18,0,.86),(.04,.04,.20))
        b((-.17,0,.79),(.20,.30,.025),'MAT_MOBILIARIO_NEGRO')
        b((.17,-.03,.79),(.16,.43,.025),'MAT_MOBILIARIO_NEGRO')
        b((.17,.37,.79),(.07,.055,.03),'MAT_MOBILIARIO_NEGRO')
        b((0,.39,.36),(.43,.20,.55),'MAT_MOBILIARIO_NEGRO')
        b((.72,0,.46),(.44,.45,.06),'MAT_MOBILIARIO_NEGRO')
        b((.92,0,.70),(.055,.45,.43),'MAT_MOBILIARIO_NEGRO')
        for x in (.56,.88):
            for y in (-.18,.18):b((x,y,.23),(.028,.028,.46))
    elif kind=='bench':
        for y in (-.16,0,.16):b((0,y,.48),(2.6,.13,.07),'MAT_MADERA_PUERTA')
        for x in (-1.1,1.1):
            for y in (-.18,.18):b((x,y,.22),(.07,.07,.44),'MAT_MADERA_PUERTA')
        b((0,0,.20),(2.3,.055,.07),'MAT_MADERA_PUERTA')
    elif kind=='office':
        b((0,0,.76),(1.5,.80,.05),'MAT_MADERA_PUERTA')
        for x in (-.67,.67):b((x,0,.36),(.10,.72,.72),'MAT_MADERA_PUERTA')
        b((0,.14,1.05),(.50,.055,.33),'MAT_MOBILIARIO_NEGRO')
        b((0,-.10,.80),(.44,.16,.025),'MAT_MOBILIARIO_NEGRO')
        b((0,-.78,.46),(.48,.48,.06),'MAT_MOBILIARIO_NEGRO')
        b((0,-1.0,.76),(.48,.06,.60),'MAT_MOBILIARIO_NEGRO')
        for x in (-.17,.17):
            for y in (-.95,-.61):b((x,y,.22),(.035,.035,.44))
    elif kind=='lab_bench':
        b((0,0,.86),(2.4,.9,.08),'MAT_CARPETA_BLANCA')
        for x in (-1.05,1.05):
            for y in (-.33,.33):b((x,y,.40),(.06,.06,.80))
        for x in (-.65,.65):
            b((x,.05,1.08),(.42,.32,.34),'MAT_ALUMINIO')
            b((x,-.12,1.08),(.30,.015,.22),'MAT_PANTALLA')
    elif kind=='rack':
        b((0,0,1.05),(.65,.75,2.1),'MAT_MOBILIARIO_NEGRO')
        for z in [.3+i*.18 for i in range(9)]:b((-.33,0,z),(.018,.6,.11),'MAT_ALUMINIO')
    elif kind=='bin':
        b((0,0,.42),(.45,.45,.84),'MAT_VERDE_SALIDA');b((0,0,.88),(.51,.5,.10),'MAT_METAL_NEGRO')
    me=mesh_parts('INSTANCE_'+kind,p);CACHE['furniture',kind]=me;return me

def furniture(kind,name,loc,floor,rz=0):
    o=put(name,furniture_mesh(kind),loc,'08',floor,'furniture',rz)
    o['obstacle']=True;OBSTACLES.append(o);return o

def teaching_front(r):
    a,b,y0,y1,z,_=r['bounds_m'];f=r['floor'];col=f'{f+1:02}';cy=(y0+y1)/2
    box(r['id']+'_TARIMA',(a+.9,cy,z+.1),(1.1,y1-y0-.5,.2),'MAT_PISO_GRIS',col,f,'furniture')
    box(r['id']+'_PIZARRA_MARCO',(a+.18,cy,z+1.8),(.075,5.2,1.4),'MAT_ALUMINIO',col,f,'whiteboard')
    box(r['id']+'_PIZARRA',(a+.225,cy,z+1.8),(.012,5.08,1.28),'MAT_BLANCO',col,f,'whiteboard')
    box(r['id']+'_ECRAN',(a+.26,cy,z+2.3),(.035,1.9,1.3),'MAT_CARPETA_BLANCA',col,f,'screen')
    box(r['id']+'_PROYECTOR',(a+3.7,cy,z+3.2),(.32,.30,.12),'MAT_BLANCO',col,f,'projector')
    beam('PROYECTOR_SOPORTE',(a+3.7,cy,z+3.26),(a+3.7,cy,z+3.68),.035,'MAT_METAL_NEGRO',col,f)
    furniture('office',r['id']+'_DOCENTE',(a+1.5,y0+1.7,z),f,math.pi/2)

def fill_room(r):
    a,b,y0,y1,z,_=r['bounds_m'];f=r['floor'];kind=r['type'];cy=(y0+y1)/2
    if kind=='classroom':
        teaching_front(r)
        rows=max(2,min(9,int((b-a-4)/1.30)))
        for row in range(rows):
            xx=a+4.5+row*1.30
            for k in range(5):
                yy=cy+(k-2)*1.62
                furniture('carpeta',f'{r["id"]}_CARPETA_{row+1:02}_{k+1}',(xx,yy,z),f)
    elif kind=='lab':
        teaching_front(r)
        for yy,angle in [(y0+.55,math.pi/2),(y1-.55,-math.pi/2)]:
            for j in range(max(1,int((b-a-5)/1.22))):
                furniture('pc',f'{r["id"]}_PC_LATERAL_{yy}_{j}',(a+4.1+j*1.22,yy,z),f,angle)
        for j in range(5):furniture('pc',f'{r["id"]}_PC_FONDO_{j}',(b-.65,cy+(j-2)*1.25,z),f,math.pi)
        for xx in (a+4.2,a+5.7,a+7.2):
            if xx<b-2.3:
                for yy in (cy-.9,cy+.9):furniture('carpeta',r['id']+'_CARPETA_CENTRAL',(xx,yy,z),f)
        furniture('rack',r['id']+'_RACK_RED',(a+1.0,y1-.65,z),f)
        empty('HAZARD_FIRE_'+r['id']+'_RACK',(a+1.,y1-.65,z+1),'hazard_anchor',f,active=False)
    elif kind=='physics_lab':
        teaching_front(r)
        for xx in [a+4+i*3 for i in range(3)]:
            for yy in (y0+2.,y1-2.):furniture('lab_bench',r['id']+'_BANCO_ELECTRONICA',(xx,yy,z),f)
    elif kind=='office':
        if 'DIRECCION' in r['id']:
            for xx in (16.7,22.8,28):furniture('office',r['id']+'_ESCRITORIO',(xx,y0+2.7,z),f)
            furniture('bench',r['id']+'_ESPERA',(25.9,8.55,z),f)
        else:
            for xx in (a+1.6,b-1.6):furniture('office',r['id']+'_ESCRITORIO',(xx,y1-2.1,z),f,math.pi)
            if 'SALA_PROFESORES' in r['id']:
                box('MESA_REUNIONES',((a+b)/2,cy,z+.76),(3.8,1.1,.08),'MAT_MADERA_PUERTA','08',f,'furniture')
                for xx in ((a+b)/2-1.5,(a+b)/2+1.5):box('MESA_PATA',(xx,cy,z+.36),(.09,.8,.72),'MAT_METAL_NEGRO','08',f,'furniture')
    # Narrow drapes at outer wall, clear of the corridor and exits.
    if f==3:
        outer=y1-.15 if r['side']==1 else y0+.15
        for xx in [a+1.2+i*3 for i in range(int((b-a-2)/3))]:
            box(r['id']+'_CORTINA',(xx,outer,z+2.2),(.38,.055,2.1),'MAT_CORTINA','04',f,'curtain')
    if kind in ('lab','classroom'):
        for xx in (a+2.8,b-2):
            box('VENTILADOR_PARED',(xx,y0+.15,z+2.65),(.35,.10,.35),'MAT_BLANCO',f'{f+1:02}',f,'fan')
    for xx in (a+3.,b-2.):
        for yy in (cy-2.,cy+2.):
            box('LUMINARIA_AULA',(xx,yy,z+3.66),(1.15,.22,.06),'MAT_BLANCO',f'{f+1:02}',f,'light_fixture')
            empty(f'LIGHT_MAIN_{r["id"]}_{xx}_{yy}',(xx,yy,z+3.55),'light_anchor',f,power_watts=28.)

def phase6():
    for r in ROOM_RECORDS:fill_room(r)
    for f in (1,2,3):
        z=(f-1)*4
        for x in (14.0,24,33,50,62,70):
            # Bench placements avoid doorway mouths (including their approach zone).
            side=1;y=12.35
            if any(abs(r['door'][0]-x)<2.8 and r['side']==side and r['floor']==f for r in ROOM_RECORDS):continue
            furniture('bench',f'P{f}_BANCA_{x}',(x,y,z),f)
        for x in (11,44,72):
            furniture('bin',f'P{f}_TACHO_{x}',(x,9.55,z),f)
        for x in range(14,85,8):
            box(f'P{f}_LUZ_PASILLO_{x}',(x,11,z+3.66),(1.1,.28,.08),'MAT_BLANCO',f'{f+1:02}',f,'light_fixture')
            empty(f'LIGHT_MAIN_P{f}_PASILLO_{x}',(x,11,z+3.5),'light_anchor',f,power_watts=24.)
        for x in (12,39,74):
            sign_y(f'SIGN_P{f}_SALIDA_{x}','SALIDA  >' if x>43 else '<  SALIDA',x,12.70,z+2.4,1.2,1,f,f'{f+1:02}','MAT_VERDE_SALIDA')
            empty(f'LIGHT_EMERG_P{f}_{x}',(x,12.55,z+2.7),'emergency_light',f)
            box('EXTINTOR_CUERPO',(x+.75,12.57,z+1.1),(.22,.18,.54),'MAT_ROJO_EXTINTOR',f'{f+1:02}',f,'extinguisher')
            box('EXTINTOR_MANIJA',(x+.75,12.57,z+1.42),(.17,.10,.08),'MAT_METAL_NEGRO',f'{f+1:02}',f,'extinguisher')
            sign_y('SIGN_EXTINTOR','EXTINTOR',x+.75,12.68,z+1.8,.65,1,f,f'{f+1:02}','MAT_ROJO_EXTINTOR')
    furniture('bench','P3_GALERIA_BANCA',(14.0,13.45,8),3)
    for y in (2.2,6.7):furniture('bench','P1_BANCA_COBERTIZO',(1.7,y,0),1,math.pi/2)
    for nm,loc,f in [('EXIT_P1_PRINCIPAL',(-2,11,0),1),('EXIT_P1_POSTERIOR',(88,11,0),1),
        ('EXIT_P1_HALL_DERECHO',(43,-2,0),1),('EXIT_P1_HALL_IZQUIERDO',(43,24,0),1),
        ('EXIT_P2_PUENTE',(43,-13.5,4),2)]:
        empty(nm,loc,'exit',f,terminal_type='bridge_to_unmodeled_destination' if f==2 else 'exterior_ground')
    # Ground-floor principal and rear entrances, hinge origin retained.
    for x,name in [(0,'PRINCIPAL'),(86,'POSTERIOR')]:
        before=set(SCENE.objects);portal_y('DOOR_P1_'+name,0,0,0,3.1,1,1,True,True,'02')
        pivot=put('P1_'+name+'_FRAME',None,(x,11,0),'02',1,'portal');pivot.rotation_euler.z=math.pi/2
        for o in set(SCENE.objects)-before-{pivot}:
            if o.parent is None:o.parent=pivot
    box('P2_FRENTE_PARAPETO',(.125,11,4.5),(.25,3.5,1),'MAT_LADRILLO_ROJO','01',2)
    window('P2_FRENTE_VENTANA',(.125,11,6.15),3.5,2.3,math.pi/2,2)
    # Security dome, floodlight and perforated black terrace gate.
    box('P3_REFLECTOR_INGRESO',(11.8,11,11.28),(.15,.38,.24),'MAT_METAL_NEGRO','04',3,'light_fixture')
    box('P3_CAMARA_SEGURIDAD',(11.8,12.5,11.12),(.17,.17,.10),'MAT_BLANCO','04',3,'camera_housing')
    for i in range(2):
        width=.75;parts=[]
        for xx in [j*width/5 for j in range(6)]:part_box(parts,(xx,0,1.25),(.025,.035,2.5),'MAT_METAL_NEGRO')
        for zz in (.05,1.1,2.45):part_box(parts,(width/2,0,zz),(width,.035,.035),'MAT_METAL_NEGRO')
        o=put('DOOR_P3_REJA_TERRAZA_'+str(i),mesh_parts('REJA_TERRAZA',parts),(7.35+i*1.6,13.8,8),'06',3,'door',math.pi/2)
        o['hinge_axis_blender']='Z';o['open_angle_rad']=math.pi/2;DOORS.append(o)
    print('Phase 6 furniture complete',len(SCENE.objects),'obstacles',len(OBSTACLES))

def setup_presentation():
    box('SUELO_CONTEXTO',(43,6,-.43),(124,75,.32),'MAT_CESPED','00',kind='presentation')
    for x in range(-4,90,3):
        box('JUNTA_VEREDA',(x,-1.35,-.026),(.016,2.2,.006),'MAT_CONCRETO_BEIGE','00',kind='presentation')
    ld=bpy.data.lights.new('SOL_DE_TRUJILLO','SUN');lo=put('SOL_DE_TRUJILLO',ld,(0,0,20),'00',kind='presentation')
    lo.rotation_euler=(math.radians(24),math.radians(-30),math.radians(-35));ld.energy=2.5;ld.angle=.15
    ld=bpy.data.lights.new('CIELO_RELLENO','AREA');lo=put('CIELO_RELLENO',ld,(30,-12,35),'00',kind='presentation');ld.energy=4000;ld.shape='DISK';ld.size=50
    def camera(n,eye,target,lens=44,ortho=None):
        data=bpy.data.cameras.new(n);o=put(n,data,eye,'00',kind='presentation')
        o.rotation_euler=(Vector(target)-o.location).to_track_quat('-Z','Y').to_euler();data.lens=lens;data.clip_end=500
        if ortho:enum_set(data,'type','ORTHO');data.ortho_scale=ortho
        return o
    SCENE.camera=camera('CAM_01_EXTERIOR',(-38,-51,39),(37,8,4),48,108)
    camera('CAM_02_FACHADA',(-30,-16,15),(6,11,5.6),48)
    camera('CAM_03_PASILLO_P3',(12.9,11,9.7),(52,11,9.7),22)
    camera('CAM_04_LAB_C',(18.2,14.3,9.7),(25.8,18.2,9.25),22)
    camera('CAM_05_INFO_5',(71.8,8.1,9.7),(59,4.6,9.35),21)
    camera('CAM_06_ESCALERA',(10.6,12.8,5.7),(4.2,16,6.3),22)
    camera('CAM_07_PLANTA_P3',(43,11,90),(43,11,8),40,95)
    SCENE.render.resolution_x=1600;SCENE.render.resolution_y=1000;SCENE.render.resolution_percentage=100
    enum_set(SCENE.render.image_settings,'file_format','PNG')
    # Render the architectural study with real-time EEVEE when available.
    try:SCENE.render.engine='BLENDER_EEVEE'
    except TypeError:pass
    print('Presentation cameras ready')
