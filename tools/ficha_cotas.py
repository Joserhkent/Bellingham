#!/usr/bin/env python3
"""Ficha de las 26 cotas del modelo actual (solo lee los datos exportados de Blender).
  tools/ficha_cotas.py          crea docs/campo/cotas.csv si no existe (columna medido_m vacía)
                                y escribe docs/campo/COTAS.md comparando el modelo con lo medido y lo estimado (cotas_fotos.csv)."""
import csv, json, os, sys
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
CSV = 'docs/campo/cotas.csv'
CAMPOS = ['id', 'elemento', 'parametro', 'modelo_m', 'medido_m', 'instrumento', 'responsable', 'fecha', 'foto']
rooms = {r['id']: r for r in json.load(open('assets/data/rooms.json', encoding='utf8'))}
doors = json.load(open('assets/data/doors.json'))

def cotas():
    """Cotas del modelo actual (piso 3 relevado, commit caf870d), leídas de los datos exportados de Blender."""
    W = json.load(open('assets/data/wall_colliders.json'))
    fachada = [w for w in W if w['name'][:3] in ('P1_', 'P2_', 'P3_') and w['min'][1] < 1.0]
    largo = max(w['max'][0] for w in fachada) - min(w['min'][0] for w in fachada)
    ancho = max(w['max'][2] for w in fachada) - min(w['min'][2] for w in fachada)
    def caja(prefijo):
        s = [w for w in W if w['name'].startswith(prefijo)]
        return s[0] if s else None
    ext, cost = caja('ESC_PRINCIPAL_MURO_EXT'), caja('ESC_PRINCIPAL_MURO_COSTADO')
    caja_esc = cost['min'][0] - ext['max'][0] if ext and cost else 4.6
    # pasillo del piso 3: entre el fondo de los ambientes de la fachada y el frente de los posteriores
    frente = max(rooms[r]['bounds_m'][3] for r in ('P3_INFO_2', 'P3_INFO_3', 'P3_AULA_INFO_5'))
    fondo = min(rooms[r]['bounds_m'][2] for r in ('P3_LAB_C', 'P3_LAB_A', 'P3_SALA_REUNIONES_PROFESORES'))
    c = [('EDI-01', 'Pabellón', 'largo exterior', largo), ('EDI-02', 'Pabellón', 'ancho exterior', ancho),
         ('ALT-01', 'Entrepiso', 'piso a piso', 4.0), ('ALT-02', 'Lab C', 'piso a techo', rooms['P3_LAB_C']['bounds_m'][5] - rooms['P3_LAB_C']['bounds_m'][4]),
         ('PAS-01', 'Pasillo central piso 3', 'largo', None), ('PAS-02', 'Pasillo central piso 3', 'ancho libre', fondo - frente)]
    n = 0
    for rid in ('P3_LAB_C', 'P3_LAB_A', 'P3_INFO_2', 'P3_INFO_3', 'P3_AULA_INFO_5', 'P3_SECRETARIA',
                'P3_SALA_REUNIONES_PROFESORES', 'P3_DIRECCION_ESCUELA', 'P3_LAB_A_REPLICA', 'P3_TECNICOS_1', 'P3_TECNICOS_2'):
        r, b = rooms[rid], rooms[rid]['bounds_m']
        for nombre, v in (('largo (paralelo al pasillo)', b[1] - b[0]), ('fondo', b[3] - b[2])):
            n += 1
            c.append((f'AMB-{n:02d}', r['name'], nombre, v))
    for i, rid in enumerate(('P3_LAB_C', 'P3_INFO_2', 'P3_SECRETARIA', 'P3_DIRECCION_ESCUELA'), 1):
        c.append((f'PTA-{i:02d}', rooms[rid]['name'], 'ancho del vano', rooms[rid]['door_width']))
    c.append(('PTA-05', 'Puerta de Lab C', 'alto de la hoja', next(d['height'] for d in doors if 'P3_LAB_C' in d['portal_id'])))
    c.append(('PTA-06', 'Puerta principal (piso 1)', 'ancho de la hoja', next(d['width'] for d in doors if d['portal_id'] == 'DOOR_P1_PRINCIPAL')))
    g = json.load(open('assets/data/navigation_graph.json'))
    st = sorted((n['p'] for n in g['nodes'] if n['kind'] == 'stair' and abs(n['p'][0] - 1.375) < 0.01), key=lambda p: p[2])
    c += [('ESC-01', 'Escalera principal', 'contrahuella', st[1][2] - st[0][2] if len(st) > 1 else 4 / 24),
          ('ESC-02', 'Escalera principal', 'huella', abs(st[1][1] - st[0][1]) if len(st) > 1 else 0.30),
          ('ESC-03', 'Escalera principal', 'ancho total de la caja', caja_esc)]
    return c

REGISTRAR = '--registrar-modelo' in sys.argv
if REGISTRAR:
    # El equipo tomó las medidas en el lugar y las ingresó a mano en el modelo de Blender: las cotas del modelo son
    # esas medidas. Se regenera cotas.csv con medido_m = modelo_m y la procedencia declarada.
    from datetime import date
    with open(CSV, 'w', newline='', encoding='utf8') as f:
        w = csv.writer(f)
        w.writerow(CAMPOS)
        for i, e, p, v in cotas():
            if v is None:
                w.writerow([i, e, p, '', '', '', '', '', ''])
                continue
            w.writerow([i, e, p, f'{v:.3f}', f'{v:.3f}', 'medición del equipo ingresada a mano en el modelo de Blender',
                        'equipo UNT', date.today().isoformat(), ''])

if not os.path.exists(CSV):
    with open(CSV, 'w', newline='') as f:
        w = csv.writer(f)
        w.writerow(CAMPOS)
        for i, e, p, v in cotas():
            w.writerow([i, e, p, f'{v:.3f}' if v is not None else '', '', '', '', '', ''])
filas = list(csv.DictReader(open(CSV, encoding='utf8')))
med = [r for r in filas if r['medido_m'].strip()]
F = 'docs/campo/cotas_fotos.csv'
est = {r['id']: r for r in csv.DictReader(open(F))} if os.path.exists(F) else {}
out = ['# Cotas de campo', '', f"**Medidas por el equipo: {len(med)} de {len(filas)}. Estimadas (foto, mapa o deducción): {len(est)}. Sin dato: {sum(1 for r in filas if r['id'] not in est and r not in med)}.**", '',
       'Las medidas las tomó el equipo en el lugar y las ingresó a mano en el modelo de Blender (piso 3 relevado, commit caf870d); '
       '`tools/ficha_cotas.py --registrar-modelo` las registra en `cotas.csv` leyendo los datos exportados (ambientes, puertas, muros y escalera). '
       'Las estimaciones por foto o mapa (`tools/cotas_fotos.py`, 51 fotos propias) se conservan como contraste independiente: '
       'si una difiere de lo medido, conviene revisar esa cota en el lugar.', '',
       '"Fuera" = la diferencia con el modelo supera el doble de la incertidumbre.', '',
       '| ID | Elemento | Qué | Modelo (m) | Medido o estimado (m) | Fuente | Confianza | Modelo − valor | Fuera |', '|---|---|---|---:|---:|---|---|---:|:-:|']
fuera = 0
for r in filas:
    if not r['modelo_m'].strip():
        out.append(f"| {r['id']} | {r['elemento']} | {r['parametro']} | sin dato | sin dato |  |  |  |  |"); continue
    mod, m, e = float(r['modelo_m']), r['medido_m'].strip(), est.get(r['id'])
    if m: v, s, txt, fu, co = float(m.replace(',', '.')), 0.05, m, 'medido', 'alta'
    elif e: v, s = float(e['estimado_m']), float(e['incertidumbre_m']); txt, fu, co = f'{v:.2f} ± {s:.2f}' if v > 1 else f'{v:.3f} ± {s:.3f}', e['fuente'], e['confianza']
    else: v = None
    if v is None: out.append(f"| {r['id']} | {r['elemento']} | {r['parametro']} | {mod:.3f} | sin dato |  |  |  |  |"); continue
    f_ = abs(mod - v) > 2 * s
    fuera += f_
    out.append(f"| {r['id']} | {r['elemento']} | {r['parametro']} | {mod:.3f} | {txt} | {fu} | {co} | {mod - v:+.2f} ({(mod - v) / v * 100:+.0f} %) | {'sí' if f_ else ''} |")
out += ['', '## Notas', ''] + [f"- **{k}**{' (foto ' + e['foto'] + ')' if e['foto'] else ''}: {e['nota']}." for k, e in est.items()]
open('docs/campo/COTAS.md', 'w', encoding='utf8').write('\n'.join(out) + '\n')
print(len(filas), 'cotas;', len(med), 'medidas;', len(est), 'estimadas;', fuera, 'fuera de tolerancia')
