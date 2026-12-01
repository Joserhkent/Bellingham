# Cotas de campo

**Medidas por el equipo: 36 de 37. Estimadas (foto, mapa o deducción): 13. Sin dato: 1.**

Las medidas las tomó el equipo en el lugar y las ingresó a mano en el modelo de Blender (piso 3 relevado, commit caf870d); `tools/ficha_cotas.py --registrar-modelo` las registra en `cotas.csv` leyendo los datos exportados (ambientes, puertas, muros y escalera). Las estimaciones por foto o mapa (`tools/cotas_fotos.py`, 51 fotos propias) se conservan como contraste independiente: si una difiere de lo medido, conviene revisar esa cota en el lugar.

"Fuera" = la diferencia con el modelo supera el doble de la incertidumbre.

| ID | Elemento | Qué | Modelo (m) | Medido o estimado (m) | Fuente | Confianza | Modelo − valor | Fuera |
|---|---|---|---:|---:|---|---|---:|:-:|
| EDI-01 | Pabellón | largo exterior | 86.220 | 86.220 | medido | alta | +0.00 (+0 %) |  |
| EDI-02 | Pabellón | ancho exterior | 22.250 | 22.250 | medido | alta | +0.00 (+0 %) |  |
| ALT-01 | Entrepiso | piso a piso | 4.000 | 4.000 | medido | alta | +0.00 (+0 %) |  |
| ALT-02 | Lab C | piso a techo | 3.750 | 3.750 | medido | alta | +0.00 (+0 %) |  |
| PAS-01 | Pasillo central piso 3 | largo | sin dato | sin dato |  |  |  |  |
| PAS-02 | Pasillo central piso 3 | ancho libre | 4.725 | 4.725 | medido | alta | +0.00 (+0 %) |  |
| AMB-01 | LAB C | largo (paralelo al pasillo) | 8.010 | 8.010 | medido | alta | +0.00 (+0 %) |  |
| AMB-02 | LAB C | fondo | 7.770 | 7.770 | medido | alta | +0.00 (+0 %) |  |
| AMB-03 | LAB A | largo (paralelo al pasillo) | 12.700 | 12.700 | medido | alta | +0.00 (+0 %) |  |
| AMB-04 | LAB A | fondo | 7.650 | 7.650 | medido | alta | +0.00 (+0 %) |  |
| AMB-05 | INFO 2 | largo (paralelo al pasillo) | 7.750 | 7.750 | medido | alta | +0.00 (+0 %) |  |
| AMB-06 | INFO 2 | fondo | 8.895 | 8.895 | medido | alta | +0.00 (+0 %) |  |
| AMB-07 | INFO 3 | largo (paralelo al pasillo) | 8.750 | 8.750 | medido | alta | +0.00 (+0 %) |  |
| AMB-08 | INFO 3 | fondo | 8.895 | 8.895 | medido | alta | +0.00 (+0 %) |  |
| AMB-09 | AULA INFO 5 | largo (paralelo al pasillo) | 14.750 | 14.750 | medido | alta | +0.00 (+0 %) |  |
| AMB-10 | AULA INFO 5 | fondo | 8.895 | 8.895 | medido | alta | +0.00 (+0 %) |  |
| AMB-11 | SECRETARÍA | largo (paralelo al pasillo) | 3.700 | 3.700 | medido | alta | +0.00 (+0 %) |  |
| AMB-12 | SECRETARÍA | fondo | 6.400 | 6.400 | medido | alta | +0.00 (+0 %) |  |
| AMB-13 | SALA DE REUNIONES DE PROFESORES | largo (paralelo al pasillo) | 3.700 | 3.700 | medido | alta | +0.00 (+0 %) |  |
| AMB-14 | SALA DE REUNIONES DE PROFESORES | fondo | 7.770 | 7.770 | medido | alta | +0.00 (+0 %) |  |
| AMB-15 | DIRECCION DE ESCUELA | largo (paralelo al pasillo) | 7.750 | 7.750 | medido | alta | +0.00 (+0 %) |  |
| AMB-16 | DIRECCION DE ESCUELA | fondo | 2.583 | 2.583 | medido | alta | +0.00 (+0 %) |  |
| AMB-17 | LAB B | largo (paralelo al pasillo) | 14.725 | 14.725 | medido | alta | +0.00 (+0 %) |  |
| AMB-18 | LAB B | fondo | 8.895 | 8.895 | medido | alta | +0.00 (+0 %) |  |
| AMB-19 | Técnicos 1 | largo (paralelo al pasillo) | 4.900 | 4.900 | medido | alta | +0.00 (+0 %) |  |
| AMB-20 | Técnicos 1 | fondo | 2.885 | 2.885 | medido | alta | +0.00 (+0 %) |  |
| AMB-21 | Técnicos 2 | largo (paralelo al pasillo) | 4.570 | 4.570 | medido | alta | +0.00 (+0 %) |  |
| AMB-22 | Técnicos 2 | fondo | 4.360 | 4.360 | medido | alta | +0.00 (+0 %) |  |
| PTA-01 | LAB C | ancho del vano | 1.500 | 1.500 | medido | alta | +0.00 (+0 %) |  |
| PTA-02 | INFO 2 | ancho del vano | 1.756 | 1.756 | medido | alta | +0.00 (+0 %) |  |
| PTA-03 | SECRETARÍA | ancho del vano | 1.300 | 1.300 | medido | alta | +0.00 (+0 %) |  |
| PTA-04 | DIRECCION DE ESCUELA | ancho del vano | 1.128 | 1.128 | medido | alta | +0.00 (+0 %) |  |
| PTA-05 | Puerta de Lab C | alto de la hoja | 2.550 | 2.550 | medido | alta | +0.00 (+0 %) |  |
| PTA-06 | Puerta principal (piso 1) | ancho de la hoja | 1.700 | 1.700 | medido | alta | +0.00 (+0 %) |  |
| ESC-01 | Escalera principal | contrahuella | 0.167 | 0.167 | medido | alta | +0.00 (+0 %) |  |
| ESC-02 | Escalera principal | huella | 0.225 | 0.225 | medido | alta | +0.00 (+0 %) |  |
| ESC-03 | Escalera principal | ancho total de la caja | 4.600 | 4.600 | medido | alta | +0.00 (+0 %) |  |

## Notas

- **ALT-01**: Techo mÃ¡s losa de 0.22 m SUPUESTA.
- **ALT-02** (foto 3.46.21 PM + 3.46.22 PM): Viga a 3.31 m (3 puertas) mÃ¡s el peralte visto en el laboratorio. Supone igual zÃ³calo y viga dentro y en el pasillo.
- **AMB-02** (foto 3.46.21 PM + 3.46.22 PM): Dos paredes opuestas del laboratorio; escala: zÃ³calo a viga. Ambiente confirmado por el equipo.
- **AMB-10** (foto 3.46.19 PM (1)): Ambiente confirmado por el equipo; escorzo sin corregir.
- **EDI-01**: Google Earth 69.97 m y Google Maps 69.28 m. Mismo edificio en ambas, medido por el equipo sobre el borde del techo; el extremo este colinda con otro techo no incluido.
- **EDI-02**: Google Earth 21.76 m y Google Maps 22.90 m. Mismo edificio en ambas, medido por el equipo sobre el borde del techo; el extremo este colinda con otro techo no incluido.
- **ESC-01** (foto 3.42.00 PM, 3.41.10 PM (3), 3.41.11 PM): 12 contrahuellas contadas por tramo en 3 fotos (24 por piso); losa de 0.22 m SUPUESTA.
- **ESC-03** (foto 3.41.10 PM (3)): Escala: una contrahuella de 48 px; las fotos 3.42.00 y 3.41.11 muestran tramos 20 % mÃ¡s anchos respecto a la contrahuella.
- **PAS-02** (foto 3.46.18 PM (2)): Hoja abierta paralela a la cÃ¡mara: 205 px por metro.
- **PTA-01** (foto 3.46.17 PM (1)): Dos hojas, marco exterior.
- **PTA-02** (foto 3.46.19 PM): Una hoja por dos, vista oblicua, media entre sin corregir y corregida; Info 5, idÃ©ntica de frente, da 1.56.
- **PTA-03** (foto 3.46.18 PM): Jamba izquierda cortada por el borde.
- **PTA-04** (foto 3.46.16 PM (3)): De frente, marco exterior.
