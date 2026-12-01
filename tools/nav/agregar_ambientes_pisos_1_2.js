// Agrega a rooms.json y al mapa "rooms" de navigation_graph.json los ambientes de los pisos 1 y 2.
//
//   node tools/nav/agregar_ambientes_pisos_1_2.js <rooms_con_pisos_1_2.json>
//
// El commit caf870d reemplazó rooms.json por los 11 ambientes del piso 3 relevado y la simulación quedó sin
// ocupantes en los pisos 1 y 2. La fuente es el rooms.json del horneado de Blender del modelo completo
// (tools/blender/Facultad_UNT/run_project.py, 30 ambientes); el piso 3 actual NO se toca. Cada ambiente se ancla al
// nodo de piso conectado con una salida más cercano al punto de su puerta (0.8 m hacia dentro), en su mismo piso;
// el ambiente se descarta si no hay ninguno a menos de 2 m. Es idempotente: no duplica ambientes.
const fs = require('fs');
const path = require('path');
const raiz = path.resolve(__dirname, '..', '..');
const fuente = process.argv[2];
if (!fuente) { console.error('Uso: node tools/nav/agregar_ambientes_pisos_1_2.js <rooms_con_pisos_1_2.json>'); process.exit(1); }

const roomsPath = path.join(raiz, 'assets/data/rooms.json');
const graphPath = path.join(raiz, 'assets/data/navigation_graph.json');
const rooms = JSON.parse(fs.readFileSync(roomsPath, 'utf8'));
const g = JSON.parse(fs.readFileSync(graphPath, 'utf8'));
const extra = JSON.parse(fs.readFileSync(fuente, 'utf8')).filter(r => r.floor === 1 || r.floor === 2);

// nodos alcanzables desde una salida
const N = g.nodes;
const adj = N.map(() => []);
for (const e of g.edges) { adj[e[0]].push(e[1]); adj[e[1]].push(e[0]); }
const alcanza = new Uint8Array(N.length);
const cola = Object.values(g.exits);
for (const i of cola) alcanza[i] = 1;
while (cola.length) { const a = cola.pop(); for (const b of adj[a]) if (!alcanza[b]) { alcanza[b] = 1; cola.push(b); } }

let agregados = 0, descartados = [];
for (const r of extra) {
    if (rooms.some(x => x.id === r.id)) continue;
    const [dx, dy] = r.door;
    const p = [dx, dy + r.side * 0.8];
    let mejor = -1, md = 2.0;
    N.forEach((n, i) => {
        if (n.kind !== 'floor' || n.floor !== r.floor || !alcanza[i]) return;
        const d = Math.hypot(n.p[0] - p[0], n.p[1] - p[1]);
        if (d < md) { md = d; mejor = i; }
    });
    if (mejor < 0) { descartados.push(r.id); continue; }
    rooms.push(r);
    g.rooms[r.id] = mejor;
    agregados++;
}
fs.writeFileSync(roomsPath, JSON.stringify(rooms, null, 2) + '\n', 'utf8');
fs.writeFileSync(graphPath, JSON.stringify(g), 'utf8');
const porPiso = {};
for (const r of rooms) porPiso[r.floor] = (porPiso[r.floor] || 0) + 1;
console.log(`agregados ${agregados}; descartados (sin nodo conectado a < 2 m): ${descartados.join(', ') || 'ninguno'}`);
console.log('ambientes por piso:', JSON.stringify(porPiso));
