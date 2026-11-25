#!/usr/bin/env python3
"""Genera docs/INFORME_EXPERIMENTAL.md y sus gráficos SVG a partir de los CSV de docs/experimentos (sin dependencias)."""
import csv, json, math, os, statistics as st
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
D = 'docs/experimentos/'
def rd(n): return list(csv.DictReader(open(D + n)))
def col(rows, c): return [float(r[c]) for r in rows]
# t de Student 97,5 % (aproximación de Cornish-Fisher, error < 0,5 % con gl >= 5)
def tcrit(gl):
    z = 1.959964
    return z + (z**3 + z) / (4 * gl) + (5 * z**5 + 16 * z**3 + 3 * z) / (96 * gl**2)
def ic(v): return tcrit(len(v) - 1) * st.stdev(v) / math.sqrt(len(v)) if len(v) > 1 else 0
def mi(v, d=1): return f'{st.mean(v):.{d}f} ± {ic(v):.{d}f}'
def grupo(rows, *k):
    g = {}
    for r in rows: g.setdefault(tuple(r[x] for x in k), []).append(r)
    return g
def pareada(a, b, c):
    """Diferencia b - a emparejada por semilla, con IC 95 %."""
    A = {r['semilla']: float(r[c]) for r in a}
    d = [float(r[c]) - A[r['semilla']] for r in b if r['semilla'] in A]
    m, e = st.mean(d), ic(d)
    return f'{m:+.1f} [{m - e:+.1f}; {m + e:+.1f}]', abs(m) > e

def barras(nombre, titulo, unidad, datos):
    W, H, x0, y0 = 560, 300, 60, 250
    top = max(m + e for _, m, e in datos) * 1.12
    w = (W - x0 - 20) / len(datos)
    o = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}" font-family="sans-serif" font-size="12">',
         f'<rect width="{W}" height="{H}" fill="#fff"/><text x="{x0}" y="20" font-size="14" font-weight="bold">{titulo}</text>']
    for k in range(5):
        v = top * k / 4; y = y0 - 205 * k / 4
        o.append(f'<line x1="{x0}" y1="{y:.1f}" x2="{W - 15}" y2="{y:.1f}" stroke="#ddd"/><text x="{x0 - 6}" y="{y + 4:.1f}" text-anchor="end" fill="#555">{v:.0f}</text>')
    for i, (l, m, e) in enumerate(datos):
        x = x0 + w * i + w * .2; h = 205 * m / top; cx = x + w * .3; eh = 205 * e / top
        o.append(f'<rect x="{x:.1f}" y="{y0 - h:.1f}" width="{w * .6:.1f}" height="{h:.1f}" fill="#2f6db3"/>'
                 f'<line x1="{cx:.1f}" x2="{cx:.1f}" y1="{y0 - h - eh:.1f}" y2="{y0 - h + eh:.1f}" stroke="#111" stroke-width="2"/>'
                 f'<text x="{cx:.1f}" y="{y0 - h - eh - 5:.1f}" text-anchor="middle">{m:.1f}</text>'
                 f'<text x="{cx:.1f}" y="{y0 + 17}" text-anchor="middle">{l}</text>')
    o.append(f'<text x="{x0}" y="{H - 10}" fill="#555">{unidad}; barra negra: IC 95 %</text></svg>')
    open(D + nombre, 'w').write('\n'.join(o))

base, antes, var = rd('resumen.csv'), rd('resumen_antes_correccion.csv'), rd('variantes.csv')
V = grupo(var, 'experimento', 'variante')
def vs(e): return {k[1]: r for k, r in V.items() if k[0] == e}
def perdidos(rows): return sum(int(r['agentes']) - int(r['evacuados']) - int(r['incapacitados']) - int(r['sin_ruta']) for r in rows)
L = []
p = L.append
p('''# Informe experimental

Generado por `tools/informe_experimental.py` a partir de los CSV de `docs/experimentos/`. Para repetirlo:

```bash
./build/run_experiments 30 60          # simulación, rutas, reproducibilidad y labios (unos 7 min)
GRAFIK_NO_VSYNC=1 ./build/grafiK --bench-voz results/bench_voz.csv   # rendimiento, con el equipo enchufado
cp results/experimentos/*.csv results/bench_voz.csv docs/experimentos/
python3 tools/informe_experimental.py
```

**Método.** Cada condición se repite con 15 o 30 semillas (1000, 1001, ...) y las variantes de un experimento comparten semillas, así que las
diferencias se calculan por pares. Los valores son media ± semiancho del IC 95 % (t de Student). Decimos que hay efecto solo si
el intervalo de la diferencia excluye el cero; no se corrige por comparaciones múltiples. Cada corrida tiene 60 agentes y 5 integrantes salvo que se indique.

## Resumen de hallazgos
''')
hall = len(L); p('')
# E1
p('## E1. Los tres escenarios\n')
p('| Escenario | Evacuados | Incapacitados | Sin ruta | Sin terminar | Tiempo total (s) | Tiempo medio (s) | p90 (s) |\n|---|---:|---:|---:|---:|---:|---:|---:|')
for (e,), r in grupo(base, 'escenario').items():
    p(f"| {e} (n={len(r)}) | {100 * sum(col(r, 'evacuados')) / sum(col(r, 'agentes')):.1f} % | {mi(col(r, 'incapacitados'), 2)} | {mi(col(r, 'sin_ruta'), 2)} | {perdidos(r)} | {mi(col(r, 't_total_s'))} | {mi(col(r, 't_medio_s'))} | {mi(col(r, 't_p90_s'))} |")
barras('e1.svg', 'E1. Tiempo total de evacuación', 'segundos', [(e, st.mean(col(r, 't_total_s')), ic(col(r, 't_total_s'))) for (e,), r in grupo(base, 'escenario').items()])
p('\n![E1](experimentos/e1.svg)\n\n"Sin ruta" son personas encerradas por fuego o escombros: el tiempo total solo cuenta a quienes salen.\n')
p('### Defecto encontrado y corregido gracias a este experimento\n')
sem = {r['semilla'] for r in antes}
desp = [r for r in base if r['semilla'] in sem]
p('| Mismas 20 semillas por escenario | Antes | Después |\n|---|---:|---:|')
p(f'| Agentes que nunca terminaban (de {sum(int(r["agentes"]) for r in antes)}) | {perdidos(antes)} | {perdidos(desp)} |')
p(f"| Replanificaciones en sismo (media) | {st.mean(col([r for r in antes if r['escenario'] == 'sismo'], 'replanificaciones')):.0f} | {st.mean(col([r for r in desp if r['escenario'] == 'sismo'], 'replanificaciones')):.0f} |")
p(f"| CPU de la corrida más lenta | {max(col(antes, 'cpu_ms')) / 1000:.1f} s | {max(col(desp, 'cpu_ms')) / 1000:.1f} s |")
p('''
Causas: (1) un agente daba por alcanzada una esquina antes de ver el punto siguiente y la repulsión del muro equilibraba su avance;
(2) un vaivén sin avance neto no se detectaba como atasco; (3) un integrante que auxiliaba a alguien encerrado buscaba ruta en cada paso y nunca evacuaba.
''')
# E2
e2 = vs('E2_poblacion')
p('## E2. ¿Cómo escala con la población? (congestión)\n\n| Agentes + 5 | Tiempo total (s) | Tiempo medio (s) | Densidad máx. (p/m²) | CPU (ms) |\n|---:|---:|---:|---:|---:|')
for k, r in e2.items(): p(f"| {k} | {mi(col(r, 't_total_s'))} | {mi(col(r, 't_medio_s'))} | {mi(col(r, 'densidad_max'), 2)} | {mi(col(r, 'cpu_ms'), 0)} |")
barras('e2.svg', 'E2. Tiempo medio según población', 'segundos', [(k, st.mean(col(r, 't_medio_s')), ic(col(r, 't_medio_s'))) for k, r in e2.items()])
d2, _ = pareada(e2['30'], e2['180'], 't_medio_s')
p(f'\n![E2](experimentos/e2.svg)\n\nDe 30 a 180 agentes el tiempo medio cambia {d2} s.\n')
def ablacion(tit, exp, ref, c, texto, nom):
    g = vs(exp)
    p(f'## {tit}\n\n| Variante | Evacuados | Incapacitados | Tiempo total (s) | Tiempo medio (s) | Diferencia pareada en {nom} |\n|---|---:|---:|---:|---:|---:|')
    for k, r in g.items():
        d, sig = pareada(g[ref], r, c) if k != ref else ('referencia', False)
        p(f"| {k} | {mi(col(r, 'evacuados'), 2)} | {mi(col(r, 'incapacitados'), 2)} | {mi(col(r, 't_total_s'))} | {mi(col(r, 't_medio_s'))} | {d}{' *' if sig else ''} |")
    p('\n`*` el IC 95 % excluye el cero. ' + texto + '\n')
    return g
ablacion('E3. ¿Sirve el costo de congestión en A*? (120 agentes)', 'E3_costo_congestion', '0.0', 't_medio_s',
         '**Resultado nulo:** en este edificio y con esta densidad el costo dinámico no acorta la evacuación. Una explicación posible, no comprobada, es que la otra escalera queda demasiado lejos para compensar la cola. Se conserva porque no empeora los tiempos, pero no afirmamos que mejore.', 'tiempo medio (s)')
g4 = ablacion('E4. ¿Cuánto cuesta perder una escalera? (sismo sin escombros)', 'E4_escalera', 'ninguna', 't_total_s', 'Todos evacúan aunque falte una escalera, pero tardan bastante más.', 'tiempo total (s)')
barras('e4.svg', 'E4. Tiempo total según escalera bloqueada', 'segundos', [(k, st.mean(col(r, 't_total_s')), ic(col(r, 't_total_s'))) for k, r in g4.items()])
p('![E4](experimentos/e4.svg)\n')
g5 = ablacion('E5. Velocidad del humo (m/s)', 'E5_humo', '0.20', 't_medio_s', 'El humo rápido frena la marcha y aumenta los incapacitados.', 'tiempo medio (s)')
g6 = ablacion('E6. Validación numérica: paso de integración (s)', 'E6_paso', '0.01', 't_medio_s', 'Reducir el paso a la mitad no debe cambiar el resultado si el integrador ha convergido. Se usa 0,02 s.', 'tiempo medio (s)')
# E7
R = rd('rutas.csv')
nr = [float(r['nodos_astar']) / float(r['nodos_dijkstra']) for r in R]
tr = [float(r['ms_astar']) / float(r['ms_dijkstra']) for r in R]
dc = max(abs(float(r['costo_astar']) - float(r['costo_dijkstra'])) for r in R)
p('## E7. A* frente a Dijkstra\n')
p(f'{len(R)} consultas (cada ambiente a su salida más cercana y pares de ambientes). A* expande el **{100 * st.median(nr):.0f} %** de los nodos de Dijkstra (mediana) '
  f'y tarda el {100 * st.median(tr):.0f} %. La diferencia máxima de costo es {dc:.3f}: ambos dan el mismo óptimo, como se espera de una heurística admisible.\n')
# E8
rep = rd('reproducibilidad.csv')
p('## E8. Reproducibilidad\n')
p(f"{len(rep)} pares de corridas con la misma semilla: diferencia máxima de tiempos de evacuación por agente = **{max(col(rep, 'diferencia_max_s')):g} s** (mismo equipo y binario).\n")
# E9
lab = rd('labios.csv')
p('## E9. Sincronía labial\n\nCorrelación entre la apertura de la boca y la envolvente del audio (6 frases). El desfase es el desplazamiento que maximiza la correlación, en pasos de 10 ms.\n\n| Modo | Correlación sin desplazar | Correlación máxima | Desfase medio absoluto (ms) |\n|---|---:|---:|---:|')
for m in ('apagada', 'por_letra', 'por_fonema'):
    r = [x for x in lab if x['modo'] == m]
    if m == 'apagada': p('| apagada | 0 (boca inmóvil) | no aplica | no aplica |'); continue
    des = [abs(x) for x in col(r, 'desfase_ms')]
    p(f"| {m} | {st.mean(col(r, 'correlacion_sin_desplazar')):.2f} | {st.mean(col(r, 'correlacion_max')):.2f} | {st.mean(des):.0f} |")
p('\nEs el desfase de la pista respecto del audio sintetizado. La reproducción añade la latencia del dispositivo (unos 60 ms estimados), que el motor resta. No se midió con cámara.\n')
# Rendimiento
b = rd('bench_voz.csv')
p('## E10. Rendimiento (sin vsync)\n\n| Condición | Media (ms) | p95 (ms) | FPS |\n|---|---:|---:|---:|')
for r in b: p(f"| {r['condicion']} | {float(r['media_ms']):.1f} | {float(r['p95_ms']):.1f} | {float(r['fps']):.0f} |")
p('\nMedido con Whisper a 4 hilos; después volvió a 8 (ver E11). Otra corrida en batería, con la GPU a 400 MHz y otro programa pesado abierto, dio unos 4 FPS (230 ms por fotograma): **la sustentación debe hacerse con el cargador y sin otros programas.**\n')
p('''## E11. Voz

- **Intérprete con texto** (sin audio): 55 frases del corpus, 100 % de intención y 0 aceptaciones indebidas. El corpus se usó para desarrollar las reglas, así que **no mide generalización**.
- **Cadena con audio:** piloto con una voz sintética de espeak-ng y 55 frases. Whisper entiende mal esa voz y **este resultado no sustituye a los tres hablantes** que exige el enunciado.

| Configuración de Whisper (voz sintética grave, sin ruido) | Intención correcta | Rechazo correcto | Aceptaciones indebidas |
|---|---:|---:|---:|
| actual (contexto recortado, voraz) | 60 % | 100 % | 0 |
| contexto >= 512 | 69 % | 90 % | 1 |
| búsqueda en haz de 5 | 67 % | 100 % | 0 |

Son diferencias de 4 o 5 frases sobre 55; no se cambia la configuración hasta tener voces reales.

Con 4 hilos en lugar de 8 la transcripción pasó de 2,3 a 3,2 s (12 frases, dos pasadas intercaladas, con otros programas abiertos: solo vale la comparación relativa). Por eso se volvió a 8 hilos, con prioridad baja.

## Limitaciones

- La geometría es una reconstrucción a partir de fotografías: hay 1 de 26 cotas medida por el equipo (alto de puerta) y 13 estimadas sobre fotos, mapa o deducción (`docs/campo/COTAS.md`). El ancho del modelo (22 m) coincide con el mapa (22,3 ± 1 m), pero el largo (86 m) supera en unos 16 m al del mapa (69,6 ± 1 m; Google Maps y Google Earth). No se determinó si el modelo está estirado o si la línea medida excluye un hall; las distancias de evacuación a lo largo del pasillo pueden estar sobrestimadas hasta un 24 %, y los vanos dobles del modelo son más anchos que lo estimado por foto, lo que actúa en sentido contrario. Los tiempos describen el modelo, no un simulacro real.
- Parámetros de velocidad y premovimiento tomados de literatura o supuestos; no se calibraron con personas del pabellón.
- `densidad_max` se cuenta en celdas enteras, por lo que es gruesa.
- Faltan tres hablantes reales con ruido y la latencia de fin de habla a acción en condiciones reales.
''')
nd = perdidos(base)
d4, _ = pareada(g4['ninguna'], g4['principal'], 't_total_s')
d5, s5 = pareada(g5['0.20'], g5['0.70'], 'incapacitados')
L[hall] = '\n'.join([
 f'1. {len(base)} corridas base: {nd} agentes sin terminar tras corregir el defecto descrito en E1 (antes {perdidos(antes)} en 60 corridas).',
 f'2. Bloquear la escalera principal alarga la evacuación {d4} s.',
 f'3. Cuadruplicar (3,5x) la velocidad del humo cambia los incapacitados en {d5} por corrida{"" if s5 else " (no significativo)"}.'.replace('Cuadruplicar (3,5x)', 'Multiplicar por 3,5'),
 '4. El costo de congestión en A* **no** produjo mejora medible.',
 f'5. A* da el mismo óptimo que Dijkstra expandiendo el {100 * st.median(nr):.0f} % de los nodos.',
 '6. La simulación es exactamente reproducible por semilla.', ''])
open('docs/INFORME_EXPERIMENTAL.md', 'w').write('\n'.join(L))
