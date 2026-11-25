#!/usr/bin/env python3
"""Ficha de las 26 cotas del modelo actual (solo lee los datos exportados de Blender).
  tools/ficha_cotas.py          crea docs/campo/cotas.csv si no existe (columna medido_m vacía)
                                y escribe docs/campo/COTAS.md con el error modelo-realidad de lo ya medido."""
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
out = ['# Cotas de campo', '', f'**{len(med)} de {len(filas)} medidas.** Los valores del modelo son estimaciones a partir de fotografías; '
       'no cuentan como medidos hasta llenar `cotas.csv` y volver a ejecutar `tools/ficha_cotas.py`.', '',
       '| ID | Elemento | Qué medir | Modelo (m) | Medido (m) | Error (m) | Error (%) |', '|---|---|---|---:|---:|---:|---:|']
err = []
for r in filas:
    m, e, p = r['medido_m'].strip(), '', ''
    if m:
        v = float(m.replace(',', '.'))
        d = float(r['modelo_m']) - v
        err.append(abs(d) / v * 100)
        e, p = f'{d:+.3f}', f'{d / v * 100:+.1f}'
    out.append(f"| {r['id']} | {r['elemento']} | {r['parametro']} | {float(r['modelo_m']):.3f} | {m} | {e} | {p} |")
if err:
    out += ['', f'Error absoluto medio: **{sum(err) / len(err):.1f} %**; máximo: {max(err):.1f} %.']
open('docs/campo/COTAS.md', 'w').write('\n'.join(out) + '\n')
print(len(filas), 'cotas,', len(med), 'medidas')
