#!/usr/bin/env python3
"""Ficha de las 26 cotas del modelo actual (solo lee los datos exportados de Blender).
  tools/ficha_cotas.py          crea docs/campo/cotas.csv si no existe (columna medido_m vacía)
                                y escribe docs/campo/COTAS.md comparando el modelo con lo medido y lo estimado (cotas_fotos.csv)."""
import csv, json, os
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
CSV = 'docs/campo/cotas.csv'
CAMPOS = ['id', 'elemento', 'parametro', 'modelo_m', 'medido_m', 'instrumento', 'responsable', 'fecha', 'foto']
rooms = {r['id']: r for r in json.load(open('assets/data/rooms.json'))}
doors = json.load(open('assets/data/doors.json'))

def cotas():
    c = [('EDI-01', 'Pabellón', 'largo exterior', 86.0), ('EDI-02', 'Pabellón', 'ancho exterior', 22.0),
         ('ALT-01', 'Entrepiso', 'piso a piso', 4.0), ('ALT-02', 'Lab C', 'piso a techo', 3.75),
         ('PAS-01', 'Pasillo central piso 3', 'largo', 86.0), ('PAS-02', 'Pasillo central piso 3', 'ancho libre', 3.5)]
    n = 0
    for rid in ('P3_LAB_C', 'P3_LAB_A', 'P3_INFO_2', 'P3_INFO_3', 'P3_AULA_INFO_5', 'P3_DEP_ACADEMICO'):
        r, b = rooms[rid], rooms[rid]['bounds_m']
        for nombre, v in (('largo (paralelo al pasillo)', b[1] - b[0]), ('fondo', b[3] - b[2])):
            n += 1
            c.append((f'AMB-{n:02d}', r['name'], nombre, v))
    for i, rid in enumerate(('P3_LAB_C', 'P3_INFO_2', 'P3_DEP_ACADEMICO', 'P3_DIRECCION_ESCUELA'), 1):
        c.append((f'PTA-{i:02d}', rooms[rid]['name'], 'ancho del vano', rooms[rid]['door_width']))
    c.append(('PTA-05', 'Puerta de Lab C', 'alto de la hoja', next(d['height'] for d in doors if 'P3_LAB_C' in d['portal_id'])))
    c += [('ESC-01', 'Escalera principal', 'contrahuella', 4 / 24), ('ESC-02', 'Escalera principal', 'huella', 0.30),
          ('ESC-03', 'Escalera principal', 'ancho total de la caja', 4.6)]
    return c

if not os.path.exists(CSV):
    with open(CSV, 'w', newline='') as f:
        w = csv.writer(f)
        w.writerow(CAMPOS)
        for i, e, p, v in cotas():
            w.writerow([i, e, p, f'{v:.3f}', '', '', '', '', ''])
filas = list(csv.DictReader(open(CSV)))
med = [r for r in filas if r['medido_m'].strip()]
F = 'docs/campo/cotas_fotos.csv'
est = {r['id']: r for r in csv.DictReader(open(F))} if os.path.exists(F) else {}
out = ['# Cotas de campo', '', f"**Medidas por el equipo: {len(med)} de {len(filas)}. Estimadas (foto, mapa o deducción): {len(est)}. Sin dato: {sum(1 for r in filas if r['id'] not in est and r not in med)}.**", '',
       'El lugar dejó de ser accesible, así que se usó metrología sobre las 51 fotos propias (`tools/cotas_fotos.py`). Una estimación **no** es una medición: '
       'si alguien mide, se llena `medido_m` en `cotas.csv` y esa manda. Un error en la escala (hoja de 2,00 m) afecta a todas las de foto en la misma proporción.', '',
       '"Fuera" = la diferencia con el modelo supera el doble de la incertidumbre.', '',
       '| ID | Elemento | Qué | Modelo (m) | Medido o estimado (m) | Fuente | Confianza | Modelo − valor | Fuera |', '|---|---|---|---:|---:|---|---|---:|:-:|']
fuera = 0
for r in filas:
    mod, m, e = float(r['modelo_m']), r['medido_m'].strip(), est.get(r['id'])
    if m: v, s, txt, fu, co = float(m.replace(',', '.')), 0.05, m, 'medido', 'alta'
    elif e: v, s = float(e['estimado_m']), float(e['incertidumbre_m']); txt, fu, co = f'{v:.2f} ± {s:.2f}' if v > 1 else f'{v:.3f} ± {s:.3f}', e['fuente'], e['confianza']
    else: v = None
    if v is None: out.append(f"| {r['id']} | {r['elemento']} | {r['parametro']} | {mod:.3f} | sin dato |  |  |  |  |"); continue
    f_ = abs(mod - v) > 2 * s
    fuera += f_
    out.append(f"| {r['id']} | {r['elemento']} | {r['parametro']} | {mod:.3f} | {txt} | {fu} | {co} | {mod - v:+.2f} ({(mod - v) / v * 100:+.0f} %) | {'sí' if f_ else ''} |")
out += ['', '## Notas', ''] + [f"- **{k}**{' (foto ' + e['foto'] + ')' if e['foto'] else ''}: {e['nota']}." for k, e in est.items()]
open('docs/campo/COTAS.md', 'w').write('\n'.join(out) + '\n')
print(len(filas), 'cotas;', len(med), 'medidas;', len(est), 'estimadas;', fuera, 'fuera de tolerancia')
