# Cotas de campo

**Medidas por el equipo: 1 de 26. Estimadas (foto, mapa o deducción): 13. Sin dato: 12.**

El lugar dejó de ser accesible, así que se usó metrología sobre las 51 fotos propias (`tools/cotas_fotos.py`). Una estimación **no** es una medición: si alguien mide, se llena `medido_m` en `cotas.csv` y esa manda. Un error en la escala (hoja de 2,00 m) afecta a todas las de foto en la misma proporción.

"Fuera" = la diferencia con el modelo supera el doble de la incertidumbre.

| ID | Elemento | Qué | Modelo (m) | Medido o estimado (m) | Fuente | Confianza | Modelo − valor | Fuera |
|---|---|---|---:|---:|---|---|---:|:-:|
| EDI-01 | Pabellón | largo exterior | 86.000 | 69.62 ± 1.00 | mapa | media | +16.38 (+24 %) | sí |
| EDI-02 | Pabellón | ancho exterior | 22.000 | 22.33 ± 1.00 | mapa | media | -0.33 (-1 %) |  |
| ALT-01 | Entrepiso | piso a piso | 4.000 | 4.01 ± 0.15 | deducido | baja | -0.01 (-0 %) |  |
| ALT-02 | Lab C | piso a techo | 3.750 | 3.79 ± 0.10 | foto | media | -0.04 (-1 %) |  |
| PAS-01 | Pasillo central piso 3 | largo | 86.000 | sin dato |  |  |  |  |
| PAS-02 | Pasillo central piso 3 | ancho libre | 3.500 | 3.60 ± 0.22 | foto | media | -0.10 (-3 %) |  |
| AMB-01 | LAB C | largo (paralelo al pasillo) | 13.000 | sin dato |  |  |  |  |
| AMB-02 | LAB C | fondo | 8.750 | 8.29 ± 0.30 | foto | media | +0.46 (+6 %) |  |
| AMB-03 | LAB A | largo (paralelo al pasillo) | 15.000 | sin dato |  |  |  |  |
| AMB-04 | LAB A | fondo | 8.750 | sin dato |  |  |  |  |
| AMB-05 | INFO 2 | largo (paralelo al pasillo) | 12.000 | sin dato |  |  |  |  |
| AMB-06 | INFO 2 | fondo | 8.750 | sin dato |  |  |  |  |
| AMB-07 | INFO 3 | largo (paralelo al pasillo) | 14.000 | sin dato |  |  |  |  |
| AMB-08 | INFO 3 | fondo | 8.750 | sin dato |  |  |  |  |
| AMB-09 | AULA INFO 5 | largo (paralelo al pasillo) | 16.000 | sin dato |  |  |  |  |
| AMB-10 | AULA INFO 5 | fondo | 8.750 | 7.80 ± 0.39 | foto | baja | +0.95 (+12 %) | sí |
| AMB-11 | DEPARTAMENTO ACADEMICO | largo (paralelo al pasillo) | 6.000 | sin dato |  |  |  |  |
| AMB-12 | DEPARTAMENTO ACADEMICO | fondo | 8.750 | sin dato |  |  |  |  |
| PTA-01 | LAB C | ancho del vano | 1.900 | 1.68 ± 0.06 | foto | alta | +0.22 (+13 %) | sí |
| PTA-02 | INFO 2 | ancho del vano | 1.900 | 1.54 ± 0.12 | foto | baja | +0.36 (+24 %) | sí |
| PTA-03 | DEPARTAMENTO ACADEMICO | ancho del vano | 1.100 | 1.23 ± 0.12 | foto | baja | -0.13 (-11 %) |  |
| PTA-04 | DIRECCION DE ESCUELA | ancho del vano | 1.100 | 1.09 ± 0.04 | foto | alta | +0.01 (+1 %) |  |
| PTA-05 | Puerta de Lab C | alto de la hoja | 2.550 | 2.00 | medido | alta | +0.55 (+27 %) | sí |
| ESC-01 | Escalera principal | contrahuella | 0.167 | 0.167 ± 0.006 | deducido | media | +0.00 (+0 %) |  |
| ESC-02 | Escalera principal | huella | 0.300 | sin dato |  |  |  |  |
| ESC-03 | Escalera principal | ancho total de la caja | 4.600 | 3.14 ± 0.60 | foto | baja | +1.46 (+46 %) | sí |

## Notas

- **ALT-01**: Techo más losa de 0.22 m SUPUESTA.
- **ALT-02** (foto 3.46.21 PM + 3.46.22 PM): Viga a 3.31 m (3 puertas) más el peralte visto en el laboratorio. Supone igual zócalo y viga dentro y en el pasillo.
- **AMB-02** (foto 3.46.21 PM + 3.46.22 PM): Dos paredes opuestas del laboratorio; escala: zócalo a viga. Ambiente confirmado por el equipo.
- **AMB-10** (foto 3.46.19 PM (1)): Ambiente confirmado por el equipo; escorzo sin corregir.
- **EDI-01**: Google Earth 69.97 m y Google Maps 69.28 m. Mismo edificio en ambas, medido por el equipo sobre el borde del techo; el extremo este colinda con otro techo no incluido.
- **EDI-02**: Google Earth 21.76 m y Google Maps 22.90 m. Mismo edificio en ambas, medido por el equipo sobre el borde del techo; el extremo este colinda con otro techo no incluido.
- **ESC-01** (foto 3.42.00 PM, 3.41.10 PM (3), 3.41.11 PM): 12 contrahuellas contadas por tramo en 3 fotos (24 por piso); losa de 0.22 m SUPUESTA.
- **ESC-03** (foto 3.41.10 PM (3)): Escala: una contrahuella de 48 px; las fotos 3.42.00 y 3.41.11 muestran tramos 20 % más anchos respecto a la contrahuella.
- **PAS-02** (foto 3.46.18 PM (2)): Hoja abierta paralela a la cámara: 205 px por metro.
- **PTA-01** (foto 3.46.17 PM (1)): Dos hojas, marco exterior.
- **PTA-02** (foto 3.46.19 PM): Una hoja por dos, vista oblicua, media entre sin corregir y corregida; Info 5, idéntica de frente, da 1.56.
- **PTA-03** (foto 3.46.18 PM): Jamba izquierda cortada por el borde.
- **PTA-04** (foto 3.46.16 PM (3)): De frente, marco exterior.
