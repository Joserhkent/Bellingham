"""Structural glTF 2.0 checks without third-party libraries."""
import json,struct,math
from pathlib import Path
ROOT=Path(__file__).resolve().parent
SIZE={5120:1,5121:1,5122:2,5123:2,5125:4,5126:4}
COUNT={'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4,'MAT2':4,'MAT3':9,'MAT4':16}

def read(path):
    b=path.read_bytes();magic,ver,size=struct.unpack_from('<4sII',b)
    assert magic==b'glTF' and ver==2 and size==len(b)
    n,typ=struct.unpack_from('<II',b,12);assert typ==0x4e4f534a
    j=json.loads(b[20:20+n]);off=20+n;ln,typ=struct.unpack_from('<II',b,off);assert typ==0x004e4942
    return j,b[off+8:off+8+ln]

def verify(path):
    j,b=read(path);assert len(j['scenes'])==1;assert not j.get('extensionsRequired')
    assert all(n.get('name')!='Cube' for n in j['nodes'])
    for v in j['bufferViews']:assert v.get('byteOffset',0)+v['byteLength']<=len(b)
    for a in j['accessors']:
        v=j['bufferViews'][a['bufferView']];stride=v.get('byteStride',SIZE[a['componentType']]*COUNT[a['type']])
        last=a.get('byteOffset',0)+(a['count']-1)*stride+SIZE[a['componentType']]*COUNT[a['type']]
        assert last<=v['byteLength']
    triangles=0
    for mesh in j['meshes']:
        for p in mesh['primitives']:
            assert p.get('mode',4)==4
            va=j['accessors'][p['attributes']['POSITION']];assert all(math.isfinite(x) for x in va['min']+va['max'])
            ia=j['accessors'][p['indices']];v=j['bufferViews'][ia['bufferView']];off=v.get('byteOffset',0)+ia.get('byteOffset',0)
            fmt={5121:'B',5123:'H',5125:'I'}[ia['componentType']]
            data=struct.unpack_from('<'+str(ia['count'])+fmt,b,off);assert not data or max(data)<va['count']
            triangles+=ia['count']//3
    for im in j.get('images',[]):assert 'bufferView' in im and im.get('mimeType')=='image/png'
    report={'file':path.name,'bytes':path.stat().st_size,'scenes':1,'nodes':len(j['nodes']),
       'unique_meshes':len(j['meshes']),'unique_mesh_triangles':triangles,'embedded_textures':len(j.get('images',[])),
       'external_dependencies':False,'required_extensions':[],'structural_checks_passed':True}
    if path.name=='Facultad_UNT.glb':
        doors=json.loads((ROOT/'doors.json').read_text());names={n['name'] for n in j['nodes']}
        assert all(d['name'] in names for d in doors)
        expected=['SIGN_P3_LAB_C','SIGN_P3_LAB_A','SIGN_P3_DEP_ACADEMICO','SIGN_P3_SALA_PROFESORES','SIGN_P3_DIRECCION_ESCUELA','SIGN_P3_INFO_2','SIGN_P3_INFO_3','SIGN_P3_AULA_INFO_5']
        assert all(n in names for n in expected)
        report['door_nodes']=len(doors);report['required_P3_signs']=True
    return report

if __name__=='__main__':
    reports=[verify(ROOT/n) for n in ('Facultad_UNT.glb','Facultad_UNT_NAV.glb')]
    (ROOT/'gltf_validation.json').write_text(json.dumps(reports,indent=2))
    print(json.dumps(reports,indent=2))
