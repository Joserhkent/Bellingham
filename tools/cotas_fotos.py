#!/usr/bin/env python3
"""Cotas estimadas sobre las fotos propias del 20/11/2026 (no son mediciones físicas). Escribe docs/campo/cotas_fotos.csv.
Principio: dos segmentos del mismo plano y casi paralelo a la cámara guardan su proporción: valor = px / px_ref * ref.
Los puntos se marcaron a mano sobre la foto a tamaño completo; cada extremo tiene un error de +-5 px.
'giro' corrige el escorzo: los lados del objeto tienen alturas distintas (hi, hd); con f = 961 px (26 mm equivalentes, SUPUESTO:
las fotos de WhatsApp no conservan EXIF) se deduce el ángulo y se divide por su coseno."""
import csv, math, os
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
F, PX = 961.0, 5.0
HOJA, SH = 2.00, 0.05     # alto de la hoja medido por el equipo (PTA-05); +-5 cm por el redondeo, asignados al procesar

def prop(px, ref_px, ref, s_ref, giro=None):
    v = px / ref_px * ref
    if giro:
        hi, hd = giro
        s = abs(hi - hd) / ((hi + hd) / 2) * (F * ref / ((hi + hd) / 2)) / v
        v /= math.sqrt(1 - min(s, 0.6) ** 2)
    e = PX * math.sqrt(2)
    return v, v * math.sqrt((e / px) ** 2 + (e / ref_px) ** 2 + (s_ref / ref) ** 2)

def media(*m):
    v = sum(x for x, _ in m) / len(m)
    return v, max(max(s for _, s in m), (max(x for x, _ in m) - min(x for x, _ in m)) / 2)

f34, f42, f32 = '3.46.17 PM (1)', '3.46.19 PM (3)', '3.46.16 PM (3)'
filas = []
def fila(i, vs, conf, fuente, foto, nota): filas.append([i, f'{vs[0]:.3f}', f'{vs[1]:.3f}', conf, fuente, foto, nota])

# Viga: alto de la hoja + montante, tres puertas distintas
viga = media(prop(897, 542, HOJA, SH), prop(903, 547, HOJA, SH), prop(973, 585, HOJA, SH))
# Zócalo pintado del pasillo (borde superior al piso), fotos 42 y 34
zoc = media(prop(300, 528, HOJA, SH), prop(280, 490, HOJA, SH))
pared, spared = viga[0] - zoc[0], math.hypot(viga[1], zoc[1]) / 2   # comparten escala: el error está correlacionado
techo = media((viga[0] + prop(62, 285, pared, spared)[0], 0.10), (viga[0] + prop(60, 270, pared, spared)[0], 0.10))

fila('PTA-01', prop(432, 525, HOJA, SH, (503, 547)), 'alta', 'foto', f34, 'Dos hojas, marco exterior')
fila('PTA-02', (media(prop(2 * 197, 522, HOJA, SH), prop(2 * 197, 522, HOJA, SH, (550, 495)))[0], 0.12), 'baja', 'foto', '3.46.19 PM', 'Una hoja por dos, vista oblicua, media entre sin corregir y corregida; Info 5, idéntica de frente, da %.2f' % prop(427, 549, HOJA, SH, (556, 542))[0])
fila('PTA-03', (media(prop(360, 607, HOJA, SH), prop(360, 607, HOJA, SH, (650, 565)))[0], 0.12), 'baja', 'foto', '3.46.18 PM', 'Jamba izquierda cortada por el borde')
fila('PTA-04', prop(317, 583, HOJA, SH), 'alta', 'foto', f32, 'De frente, marco exterior')
fila('ALT-02', techo, 'media', 'foto', '3.46.21 PM + 3.46.22 PM', 'Viga a %.2f m (3 puertas) más el peralte visto en el laboratorio. Supone igual zócalo y viga dentro y en el pasillo' % viga[0])
fila('PAS-02', prop(739, 205, 1.0, 0.05), 'media', 'foto', '3.46.18 PM (2)', 'Hoja abierta paralela a la cámara: 205 px por metro')
fila('AMB-02', media(prop(1032, 270, pared, spared), prop(1085, 285, pared, spared)), 'media', 'foto', '3.46.21 PM + 3.46.22 PM', 'Dos paredes opuestas del laboratorio; escala: zócalo a viga. Ambiente confirmado por el equipo')
fila('AMB-10', prop(610, 170, pared, spared), 'baja', 'foto', '3.46.19 PM (1)', 'Ambiente confirmado por el equipo; escorzo sin corregir')
fila('ESC-01', ((techo[0] + 0.22) / 24, 0.15 / 24), 'media', 'deducido', '3.42.00 PM, 3.41.10 PM (3), 3.41.11 PM', '12 contrahuellas contadas por tramo en 3 fotos (24 por piso); losa de 0.22 m SUPUESTA')
fila('ALT-01', (techo[0] + 0.22, 0.15), 'baja', 'deducido', '', 'Techo más losa de 0.22 m SUPUESTA')
esc = prop(902, 48, (techo[0] + 0.22) / 24, 0.15 / 24)
fila('ESC-03', (esc[0], 0.6), 'baja', 'foto', '3.41.10 PM (3)', 'Escala: una contrahuella de 48 px; las fotos 3.42.00 y 3.41.11 muestran tramos 20 % más anchos respecto a la contrahuella')
# Google Earth 25/11/2026 (equipo) y Google Maps (registro previo en pabellon_piso3.json). Mínimo +-1 m por borde de techo
for i, vs in (('EDI-01', (69.97, 69.28)), ('EDI-02', (21.76, 22.90))):
    m = sum(vs) / 2
    fila(i, (m, max(1.0, abs(vs[0] - vs[1]) / 2)), 'media', 'mapa', '', f'Google Earth {vs[0]:.2f} m y Google Maps {vs[1]:.2f} m. Mismo edificio en ambas, medido por el equipo sobre el borde del techo; el extremo este colinda con otro techo no incluido')
filas.sort()
with open('docs/campo/cotas_fotos.csv', 'w', newline='') as f:
    w = csv.writer(f)
    w.writerow(['id', 'estimado_m', 'incertidumbre_m', 'confianza', 'fuente', 'foto', 'nota'])
    w.writerows(filas)
print(f'{len(filas)} cotas estimadas; viga {viga[0]:.2f}+-{viga[1]:.2f}, zócalo {zoc[0]:.2f}, techo {techo[0]:.2f}')
