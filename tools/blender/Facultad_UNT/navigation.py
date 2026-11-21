"""Deterministic navigation bake and graph validation, no external dependencies."""
import bpy, math, json, heapq
from mathutils import Vector
from collections import deque

def bake(u,cell=.25,radius=.20):
    bpy.context.view_layer.update()
    nodes=[];edges=[];layers={};verts=[];faces=[];vlookup={};nav_objects=[]
    blockers={f:[] for f in (1,2,3)}
    for o in u.SCENE.objects:
        if o.type!='MESH' or o.get('semantic') not in ('structure','wall','wainscot','baseboard','furniture','door','railing','hvac'):continue
        if o.name.startswith(('ESC_PRINCIPAL_P','ESC_POSTERIOR_P')) and o.get('semantic')=='railing':continue
        bb=[o.matrix_world@Vector(v) for v in o.bound_box]
        lo=[min(v[k] for v in bb) for k in range(3)];hi=[max(v[k] for v in bb) for k in range(3)]
        for f in (1,2,3):
            z=(f-1)*4
            if lo[2]<z+1.8 and hi[2]>z+.08:
                pad=radius+cell/2
                blockers[f].append((lo[0]-pad,hi[0]+pad,lo[1]-pad,hi[1]+pad,o.name))
    def node(p,f,kind='floor'):
        i=len(nodes);nodes.append({'p':[round(float(x),4) for x in p],'floor':f,'kind':kind});return i
    def edge(a,b,kind='walk',door=None):
        w=math.dist(nodes[a]['p'],nodes[b]['p']);e=[a,b,round(w,5),kind]
        if door:e.append(door)
        edges.append(e)
    def mesh_surface(name,vs,fs,f,kind):
        me=bpy.data.meshes.new(name);me.from_pydata(vs,[],fs);me.materials.append(u.MAT['MAT_NAVMESH']);me.update()
        o=u.put(name,me,(0,0,0),'10',f,'navmesh');o['agent_radius_m']=radius;o['cell_size_m']=cell;o['surface_kind']=kind
        o.hide_render=True;u.enum_set(o,'display_type','WIRE');nav_objects.append(o)
    for f in (1,2,3):
        z=(f-1)*4;cells=set()
        # Cell-centre membership in floor and exterior egress footprints.
        for ix in range(-16,360):
            x=(ix+.5)*cell
            for iy in range(-56,100):
                y=(iy+.5)*cell
                inside=0<x<86 and 0<y<22 and (x>=3 or y>=9.25)
                if f==1:
                    inside |= (-3<x<=0 and 9.25<y<12.75) or (86<=x<89 and 9.25<y<12.75)
                    inside |= (40.8<x<45.2 and (-2.5<y<=0 or 22<=y<24.5))
                if f==2:inside |= 41.25<x<44.75 and -14<y<=0
                # Shafts do not have horizontal floor; ramps are baked separately.
                if any(sx<x<sx+5.2 and 14<y<18.6 for sx in (2,76)):inside=False
                # Front gallery wall backs onto an unobserved service volume.
                if f==3 and 12<x<16 and y>13:inside=False
                if inside:cells.add((ix,iy))
        for x0,x1,y0,y1,name in blockers[f]:
            for ix in range(math.floor(x0/cell),math.ceil(x1/cell)):
                x=(ix+.5)*cell
                if x<x0 or x>x1:continue
                for iy in range(math.floor(y0/cell),math.ceil(y1/cell)):
                    y=(iy+.5)*cell
                    if y0<=y<=y1:cells.discard((ix,iy))
        layer={}
        for ix,iy in sorted(cells):layer[ix,iy]=node(((ix+.5)*cell,(iy+.5)*cell,z),f)
        for (ix,iy),a in layer.items():
            for q in ((ix+1,iy),(ix,iy+1)):
                if q in layer:edge(a,layer[q])
        vs=[];fs=[];lut={}
        def vertex(x,y):
            key=(x,y)
            if key not in lut:lut[key]=len(vs);vs.append((x*cell,y*cell,z+.014))
            return lut[key]
        for ix,iy in sorted(cells):
            a,b,c,d=[vertex(x,y) for x,y in ((ix,iy),(ix+1,iy),(ix+1,iy+1),(ix,iy+1))]
            fs.extend([(a,b,c),(a,c,d)])
        mesh_surface(f'NAV_P{f}_TRANSITABLE',vs,fs,f,'floor_grid')
        layers[f]=layer
    def nearest(p,f,limit=1.):
        ix=int(math.floor(p[0]/cell));iy=int(math.floor(p[1]/cell));n=math.ceil(limit/cell)
        candidates=[layers[f][x,y] for x in range(ix-n,ix+n+1) for y in range(iy-n,iy+n+1) if (x,y) in layers[f]]
        if not candidates:raise RuntimeError(f'No walkable node near {p}, floor {f}')
        best=min(candidates,key=lambda a:math.dist(nodes[a]['p'],p))
        if math.dist(nodes[best]['p'],p)>limit:raise RuntimeError(f'Nearest node too far from {p}')
        return best
    # Each U stair has two ramps joined across its actual half-height landing.
    for sx,label in [(2,'PRINCIPAL'),(76,'POSTERIOR')]:
        for f in (1,2):
            z=(f-1)*4
            points=[(sx+5.25,15.05,z),(sx+1.6,15.05,z+2),
                    (sx+.8,15.05,z+2),(sx+.8,17.55,z+2),
                    (sx+1.6,17.55,z+2),(sx+5.25,17.55,z+4)]
            seq=[]
            for j,(a,b) in enumerate(zip(points,points[1:])):
                n=max(1,math.ceil(math.dist(a,b)/.35))
                for k in range(n):
                    t=k/n;seq.append(node(tuple(a[d]*(1-t)+b[d]*t for d in range(3)),f,'stair' if j in (0,4) else 'landing'))
            seq.append(node(points[-1],f+1,'stair'))
            for a,b in zip(seq,seq[1:]):edge(a,b,'stairs_'+label.lower())
            edge(nearest(points[0],f,.6),seq[0],'stairs_'+label.lower())
            edge(seq[-1],nearest(points[-1],f+1,.6),'stairs_'+label.lower())
            vs=[(sx+5.25,14.28,z+.014),(sx+1.6,14.28,z+2.014),(sx+1.6,15.82,z+2.014),(sx+5.25,15.82,z+.014),
                (sx+.23,14.28,z+2.014),(sx+1.6,14.28,z+2.014),(sx+1.6,18.32,z+2.014),(sx+.23,18.32,z+2.014),
                (sx+1.6,16.78,z+2.014),(sx+5.25,16.78,z+4.014),(sx+5.25,18.32,z+4.014),(sx+1.6,18.32,z+2.014)]
            mesh_surface(f'NAV_ESC_{label}_P{f}_P{f+1}',vs,[(3,2,1,0),(4,5,6,7),(8,9,10,11)],f,'stair_ramps')
    adj=[[] for _ in nodes]
    for a,b,w,*_ in edges:adj[a].append((b,w));adj[b].append((a,w))
    exits={}
    for o in u.COL['09'].objects:
        if o.get('semantic')=='exit':exits[o.name]=nearest(tuple(o.location),o['floor'],.7)
    # Flood from the principal exit: remove inaccessible voids from exported navmesh.
    reached=set([exits['EXIT_P1_PRINCIPAL']]);q=deque(reached)
    while q:
        a=q.popleft()
        for b,w in adj[a]:
            if b not in reached:reached.add(b);q.append(b)
    rooms={};unreachable=[]
    for r in u.ROOM_RECORDS:
        a,b,y0,y1,z,_=r['bounds_m'];d=r['door'];side=r['side']
        p=(d[0],d[1]+side*.8,z)
        try:i=nearest(p,r['floor'],1.2)
        except RuntimeError:unreachable.append(r['id']);continue
        rooms[r['id']]=i
        if i not in reached:unreachable.append(r['id'])
    missing_exits=[x for x,i in exits.items() if i not in reached]
    # Annotate doorway crossing edges for runtime door/hazard filtering.
    door_edges=0
    for e in edges:
        if e[3]!='walk':continue
        a=nodes[e[0]];b=nodes[e[1]]
        if a['p'][1]==b['p'][1]:continue
        for r in u.ROOM_RECORDS:
            if a['floor']!=r['floor']:continue
            dx,dy,dz=r['door']
            if abs(a['p'][0]-dx)<r['door_width']/2 and (a['p'][1]-dy)*(b['p'][1]-dy)<=0:
                e[3]='door';e.append('DOOR_'+r['id']);door_edges+=1;break
    # Keep only the physically connected component; isolated service voids are not routes.
    discarded=len(nodes)-len(reached)
    remap={old:new for new,old in enumerate(sorted(reached))}
    nodes_final=[nodes[i] for i in sorted(reached)]
    edges_final=[[remap[e[0]],remap[e[1]]]+e[2:] for e in edges if e[0] in reached and e[1] in reached]
    for f,layer in layers.items():
        o=bpy.data.objects[f'NAV_P{f}_TRANSITABLE'];bm=bmesh.new();bm.from_mesh(o.data)
        bad=[]
        for face in bm.faces:
            c=face.calc_center_median();ix=math.floor(c.x/cell);iy=math.floor(c.y/cell)
            if layer.get((ix,iy)) not in reached:bad.append(face)
        if bad:
            bmesh.ops.delete(bm,geom=bad,context='FACES')
            loose=[v for v in bm.verts if not v.link_faces]
            if loose:bmesh.ops.delete(bm,geom=loose,context='VERTS')
        bm.to_mesh(o.data);bm.free()
    doc={'schema':'unt.navigation.v1','units':'metres','coordinates':'BLENDER_Z_UP',
         'gltf_conversion':'(x,y,z)_Blender -> (x,z,-y)_glTF; exporter export_yup=true',
         'cell_size_m':cell,'agent_radius_m':radius,'door_state':'open_as_modelled',
         'warning':'Estimated geometry, not a verified emergency egress design. Re-bake after geometry/door state changes.',
         'nodes':nodes_final,'edges':edges_final,
         'exits':{k:remap[v] for k,v in exits.items() if v in remap},
         'rooms':{k:remap[v] for k,v in rooms.items() if v in remap},
         'edge_fields':['a','b','distance_m','kind','optional_door_id']}
    u.OUT.joinpath('navigation_graph.json').write_text(json.dumps(doc,separators=(',',':')),encoding='utf8')
    report={'nodes':len(nodes_final),'edges':len(edges_final),'door_crossing_edges':door_edges,
        'discarded_inaccessible_cells':discarded,'rooms_checked':len(u.ROOM_RECORDS),
        'unreachable_rooms':unreachable,'unreachable_exits':missing_exits,'connected':not unreachable and not missing_exits}
    u.OUT.joinpath('navigation_validation.json').write_text(json.dumps(report,indent=2),encoding='utf8')
    print(json.dumps(report))
    return report

import bmesh
