"""A* / Dijkstra example using standard Python only.
python3 navigation_demo.py --room P3_AULA_INFO_5 --exit EXIT_P1_PRINCIPAL
python3 navigation_demo.py --validate
Coordinates in graph/rooms/doors JSON use Blender Z-up metres.
"""
import json, heapq, math, argparse
from pathlib import Path
ROOT=Path(__file__).resolve().parent

def adjacency(g,blocked=()):
    a=[[] for _ in g['nodes']]
    for edge in g['edges']:
        u,v,w,kind,*door=edge
        if kind in blocked or any(d in blocked for d in door):continue
        a[u].append((v,w));a[v].append((u,w))
    return a

def path(g,start,goal,blocked=(),astar=True):
    a=adjacency(g,blocked);pts=g['nodes'];dist={start:0};prev={};q=[(0,0,start)]
    while q:
        _,cost,u=heapq.heappop(q)
        if cost!=dist.get(u):continue
        if u==goal:
            route=[u]
            while route[-1]!=start:route.append(prev[route[-1]])
            return cost,list(reversed(route))
        for v,w in a[u]:
            alt=cost+w
            if alt<dist.get(v,float('inf')):
                dist[v]=alt;prev[v]=u
                h=math.dist(pts[v]['p'],pts[goal]['p']) if astar else 0
                heapq.heappush(q,(alt+h,alt,v))
    return float('inf'),[]

def validate(g):
    scenarios={}
    for label,blocked in [('normal',()),('principal_blocked',('stairs_principal',)),('posterior_blocked',('stairs_posterior',))]:
        a=adjacency(g,blocked);dist={v:0 for k,v in g['exits'].items() if k.startswith('EXIT_P1')};q=[(0,v) for v in dist];heapq.heapify(q)
        while q:
            cost,u=heapq.heappop(q)
            if cost!=dist[u]:continue
            for v,w in a[u]:
                alt=cost+w
                if alt<dist.get(v,float('inf')):dist[v]=alt;heapq.heappush(q,(alt,v))
        missing=[k for k,v in g['rooms'].items() if v not in dist]
        scenarios[label]={'reachable_rooms':len(g['rooms'])-len(missing),'unreachable_rooms':missing,
          'room_distances_to_ground_exit_m':{k:round(dist[v],2) for k,v in g['rooms'].items() if v in dist}}
    a_cost,a_path=path(g,g['rooms']['P3_AULA_INFO_5'],g['exits']['EXIT_P1_PRINCIPAL'])
    d_cost,d_path=path(g,g['rooms']['P3_AULA_INFO_5'],g['exits']['EXIT_P1_PRINCIPAL'],astar=False)
    assert abs(a_cost-d_cost)<1e-5
    report={'scenarios':scenarios,'astar_matches_dijkstra':True,'example_Info5_to_front_m':round(a_cost,3)}
    (ROOT/'route_tests.json').write_text(json.dumps(report,indent=2),encoding='utf8')
    print(json.dumps({k:{'reachable_rooms':v['reachable_rooms'],'unreachable_rooms':v['unreachable_rooms']} for k,v in scenarios.items()},indent=2))
    print('A* = Dijkstra, example length:',round(a_cost,3),'m')
    assert all(not v['unreachable_rooms'] for v in scenarios.values())

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--room',default='P3_AULA_INFO_5');p.add_argument('--exit',default='EXIT_P1_PRINCIPAL');p.add_argument('--validate',action='store_true');p.add_argument('--block',action='append',default=[]);args=p.parse_args()
    g=json.loads((ROOT/'navigation_graph.json').read_text())
    if args.validate:validate(g)
    else:
        cost,route=path(g,g['rooms'][args.room],g['exits'][args.exit],args.block)
        print(json.dumps({'distance_m':cost,'points_blender':[g['nodes'][i]['p'] for i in route]},indent=2))
