> **Ficha vigente: [COTAS.md](COTAS.md) / [cotas.csv](cotas.csv).** La tabla de 26 cotas de la sección 6 corresponde a un modelo anterior (69,28 m) y ya no se usa.

# GUÍA Y KIT DE MEDICIÓN DE CAMPO: LEVANTAMIENTO ARQUITECTÓNICO
## Pabellón de la Escuela Profesional de Informática - Universidad Nacional de Trujillo (UNT)
### Tercer Piso (Nivel +7.00 m estimado)

---

## 1. Datos Generales y Ficha de Misión

- **Institución:** Universidad Nacional de Trujillo (UNT) - Facultad de Ciencias Físicas y Matemáticas.
- **Inmueble:** Pabellón de Informática (Coordenadas WGS84: `-8.1129962, -79.0378095`).
- **Nivel Objetivo:** **Tercer Piso** (2 plantas inferiores: 1.er piso = planta baja / nivel 0.00 m).
- **Finalidad:** Construcción del gemelo digital inteligente en 3D para simulación de evacuación ante emergencias (Computación Gráfica 2026).
- **Equipo de Levantamiento:**
  1. **Joserh Kent** (Líder / Coordinador de campo y control de calidad métrica).
  2. **Jean Pierre** (Operador de distanciómetro láser y verificación de cotas).
  3. **Joaquin Charcape** (Controlador de ficha de campo y dibujo de croquis).
  4. **Alex Velasquez** (Operador de cinta métrica de tramos largos y balizas).
  5. **Arnold Vasquez** (Registro fotográfico con testigo métrico y verificación de vanos).

---

## 2. Equipamiento e Instrumental Obligatorio

| Equipo | Especificación / Rango | Propósito Principal |
|:---|:---|:---|
| **Distanciómetro Láser** | Rango $\ge 40\text{ m}$, precisión $\pm 1.5\text{ mm}$ | Medición de pasillo longitudinal, profundidad de aulas y alturas. |
| **Cinta Métrica de Acero/Fibra** | Longitud $30\text{ m}$ o $50\text{ m}$, milimetrada | Calibración y verificación de cotas acumuladas en pasillo. |
| **Flexómetro de Bolsillo** | Longitud $5\text{ m}$ u $8\text{ m}$ | Espesor de muros, columnas, jambas y vanos de puertas. |
| **Nivel de Burbuja / Láser** | Longitud $60\text{ cm}$ | Verificación de verticalidad en muros y antepechos. |
| **Tablero con Pinza (Clipboard)** | Formato A4 rígido | Soporte para hojas de anotación y croquis de campo. |
| **Cámara / Smartphone** | Sensor $\ge 12\text{ MP}$ | Registro visual con testigo métrico (regla de contraste). |
| **Cinta de Enmascarar (Masking)** | Ancho 1 pulgada | Marcado temporal de estaciones sin dañar la pintura. |

---

## 3. Tolerancias y Criterios de Calidad

Para asegurar la rigurosidad técnica sin inventar datos físicos:

1. **Longitud Total del Edificio ($69.28\text{ m}$ estimado):** Error admisible $\le \pm 0.10\text{ m}$ ($10\text{ cm}$).
2. **Ancho Libre de Pasillos ($2.00\text{ m}$ estimado):** Error admisible $\le \pm 0.02\text{ m}$ ($2\text{ cm}$).
3. **Vanos y Puertas de Evacuación:** Error admisible $\le \pm 0.01\text{ m}$ ($1\text{ cm}$).
4. **Columnas y Elementos Estructurales:** Error admisible $\le \pm 0.01\text{ m}$ ($1\text{ cm}$).
5. **Alturas de Entrepiso y Antepechos:** Error admisible $\le \pm 0.02\text{ m}$ ($2\text{ cm}$).
6. **Regla de Cierre de Poligonal:** En todo ambiente cerrado, la suma de tramos interiores debe coincidir con la cota exterior total dentro de una tolerancia menor al 1%:
   $$\left| L_{\text{exterior}} - \sum (L_{\text{interior}} + e_{\text{muro}}) \right| \le 0.05\text{ m}$$

---

## 4. Estrategia de Trabajo en Campo (Secuencia de 5 Fases)

Para maximizar la eficiencia y evitar pérdidas de tiempo durante el horario permitido en la universidad:

### Fase A: Eje Vertebral Longitudinal (30 minutos)
- **Objetivo:** Establecer la línea base de referencia del tercer piso.
- **Acción:** Ubicar el distanciómetro en el extremo Este del pasillo central (acceso a escaleras Este) y disparar al extremo Oeste (escaleras Oeste).
- Anotar la cota continua y luego marcar estaciones intermedias frente a cada puerta de acceso.

### Fase B: Salidas de Emergencia y Vanos (25 minutos)
- **Objetivo:** Definir las capacidades de flujo de evacuación.
- **Acción:** Medir el ancho libre de paso (luz entre marcos) de:
  - Puerta de acceso a Escalera Este.
  - Puerta de acceso a Escalera Oeste.
  - Puertas de acceso a aulas y laboratorios.
  - Sentido de apertura (hacia adentro o hacia afuera).

### Fase C: Crujías y Ambientes Interiores (40 minutos)
- **Objetivo:** Geometría de aulas de clase, laboratorios de cómputo y oficinas.
- **Acción:** Para cada ambiente accesible, medir ancho ($X$) y largo ($Z$) en dos puntos distintos para verificar paralelismo.
- Anotar espesor de tabiques divisorios ($e \approx 0.15\text{ m}$ o $0.25\text{ m}$).

### Fase D: Elementos Estructurales y Obstáculos Fijos (25 minutos)
- **Objetivo:** Ubicación exacta de columnas y constricciones para el grafo de navegación.
- **Acción:** Medir sección transversal de columnas ($b \times h$), distancia entre ejes de columnas contiguas, y ubicación de gabinetes contra incendios o extintores.

### Fase E: Alturas y Cotas Verticales (15 minutos)
- **Objetivo:** Modelo 3D volumétrico exacto.
- **Acción:** Medir altura de piso a cielorraso/losa, altura de antepecho de ventanas, peralte de vigas descolgadas, y desnivel de peldaños en escaleras.

---

## 5. Convención de Codificación y Metadatos

Cada cota anotada debe registrarse en el archivo estructurado (`assets/data/pabellon_piso3.json`) con los siguientes metadatos:

- **ID de Cota:** Prefijo `P3` (Piso 3) + Código de Elemento + Número secuencial.
  - `P3-PAS-XX`: Pasillo o corredor.
  - `P3-AUL-XX`: Aula de clase o laboratorio.
  - `P3-PTO-XX`: Puerta o vano de evacuación.
  - `P3-COL-XX`: Columna estructural.
  - `P3-ALT-XX`: Altura vertical o desnivel.
- **Fuentes Válidas:**
  - `"medido"`: Medición física directa con distanciómetro o cinta en campo.
  - `"plano"`: Cota extraída de plano arquitectónico/estructural oficial (con ID de plano).
  - `"estimado (mapa)"`: Estimación satelital o cartográfica previa.
  - `"estimado (memoria)"`: Valor referencial recordado por el equipo, pendiente de confirmación.

---

## 6. Ficha de Registro de Campo (Plantilla de Levantamiento)

| ID Cota | Elemento / Ubicación | Parámetro | Valor Preliminar | Valor Medido (m) | Fuente | Responsable | Firma / V°B° |
|:---|:---|:---:|:---:|:---:|:---:|:---:|:---:|
| `P3-EDI-01` | Longitud total pabellón (E-O) | Largo exterior | $69.28\text{ m}$ | `[             ]` | `[ medido ]` | `[             ]` | `[       ]` |
| `P3-EDI-02` | Ancho total pabellón (N-S) | Ancho exterior | $22.90\text{ m}$ | `[             ]` | `[ medido ]` | `[             ]` | `[       ]` |
| `P3-ALT-01` | Nivel piso terminado Piso 3 | Elevación Z | $+7.00\text{ m}$ | `[             ]` | `[ medido ]` | `[             ]` | `[       ]` |
| `P3-ALT-02` | Altura libre piso a losa | Altura Y | $2.80\text{ m}$ | `[             ]` | `[ medido ]` | `[             ]` | `[       ]` |
| `P3-PAS-01` | Pasillo principal longitudinal | Largo libre | $64.00\text{ m}$ | `[             ]` | `[ medido ]` | `[             ]` | `[       ]` |
| `P3-PAS-02` | Pasillo principal longitudinal | Ancho libre | $2.40\text{ m}$ | `[             ]` | `[ medido ]` | `[             ]` | `[       ]` |
| `P3-PTO-01` | Salida de Emergencia Este | Ancho libre | $1.20\text{ m}$ | `[             ]` | `[ medido ]` | `[             ]` | `[       ]` |
| `P3-PTO-02` | Salida Principal Oeste | Ancho libre | $1.40\text{ m}$ | `[             ]` | `[ medido ]` | `[             ]` | `[       ]` |
| `P3-PTO-03` | Puerta Laboratorio Cómputo 1 | Ancho luz | $1.00\text{ m}$ | `[             ]` | `[ medido ]` | `[             ]` | `[       ]` |
| `P3-PTO-04` | Puerta Laboratorio Cómputo 2 | Ancho luz | $1.00\text{ m}$ | `[             ]` | `[ medido ]` | `[             ]` | `[       ]` |
| `P3-PTO-05` | Puerta Sala de Servidores | Ancho luz | $0.90\text{ m}$ | `[             ]` | `[ medido ]` | `[             ]` | `[       ]` |
| `P3-PTO-06` | Puerta Aula Magna / Conferencia | Ancho luz | $1.20\text{ m}$ | `[             ]` | `[ medido ]` | `[             ]` | `[       ]` |
| `P3-AUL-01` | Laboratorio Cómputo 1 (Oeste) | Ancho X | $8.50\text{ m}$ | `[             ]` | `[ medido ]` | `[             ]` | `[       ]` |
| `P3-AUL-02` | Laboratorio Cómputo 1 (Oeste) | Largo Z | $9.80\text{ m}$ | `[             ]` | `[ medido ]` | `[             ]` | `[       ]` |
| `P3-AUL-03` | Laboratorio Cómputo 2 (Centro) | Ancho X | $8.50\text{ m}$ | `[             ]` | `[ medido ]` | `[             ]` | `[       ]` |
| `P3-AUL-04` | Laboratorio Cómputo 2 (Centro) | Largo Z | $9.80\text{ m}$ | `[             ]` | `[ medido ]` | `[             ]` | `[       ]` |
| `P3-AUL-05` | Sala de Servidores / Redes | Ancho X | $5.20\text{ m}$ | `[             ]` | `[ medido ]` | `[             ]` | `[       ]` |
| `P3-AUL-06` | Sala de Servidores / Redes | Largo Z | $6.50\text{ m}$ | `[             ]` | `[ medido ]` | `[             ]` | `[       ]` |
| `P3-AUL-07` | Aula de Docentes / Informática | Ancho X | $12.00\text{ m}$ | `[             ]` | `[ medido ]` | `[             ]` | `[       ]` |
| `P3-AUL-08` | Aula de Docentes / Informática | Largo Z | $9.80\text{ m}$ | `[             ]` | `[ medido ]` | `[             ]` | `[       ]` |
| `P3-COL-01` | Columna tipo pasillo norte | Sección (X x Z)| $0.40 \times 0.60\text{ m}$| `[             ]` | `[ medido ]` | `[             ]` | `[       ]` |
| `P3-COL-02` | Columna tipo pasillo sur | Sección (X x Z)| $0.40 \times 0.60\text{ m}$| `[             ]` | `[ medido ]` | `[             ]` | `[       ]` |
| `P3-ESC-01` | Escalera Este (Salida Auxiliar)| Ancho tramo | $1.50\text{ m}$ | `[             ]` | `[ medido ]` | `[             ]` | `[       ]` |
| `P3-ESC-02` | Escalera Oeste (Salida Principal)| Ancho tramo | $1.80\text{ m}$ | `[             ]` | `[ medido ]` | `[             ]` | `[       ]` |
| `P3-ANT-01` | Antepecho ventanas fachada norte| Altura Y | $1.10\text{ m}$ | `[             ]` | `[ medido ]` | `[             ]` | `[       ]` |
| `P3-ANT-02` | Antepecho ventanas fachada sur | Altura Y | $1.10\text{ m}$ | `[             ]` | `[ medido ]` | `[             ]` | `[       ]` |

---

## 7. Croquis de Planta Referencial (Nivel 3)

```
        NORTE (Orientación eje longitudinal: 130° respecto al Norte Geográfico)
  +-----------------------------------------------------------------------------------+
  |  [Escalera Oeste]      LABORATORIO 1          LABORATORIO 2       [Escalera Este] |
  |   (Salida P3-ESC-02)    (P3-AUL-01/02)         (P3-AUL-03/04)      (P3-ESC-01)    |
  |                           [P3-PTO-03]            [P3-PTO-04]                      |
  |===================== PASILLO PRINCIPAL LONGITUDINAL (P3-PAS-01) ==================|
  |                           [P3-PTO-05]            [P3-PTO-06]                      |
  |                      SALA DE SERVIDORES        AULA DE DOCENTES                   |
  |                        (P3-AUL-05/06)           (P3-AUL-07/08)                    |
  +-----------------------------------------------------------------------------------+
                                        SUR
```

---

## 8. Protocolo de Cierre de Jornada y Digitalización

1. **Revisión In Situ (10 minutos antes de retirarse):** El coordinador Joserh Kent verifica que no existan casillas vacías en la columna "Valor Medido".
2. **Fotografía de Respaldo:** Fotografiar las hojas físicas de registro firmadas antes de salir de la UNT.
3. **Transcripción a JSON:** Trasladar inmediatamente las medidas al archivo `assets/data/pabellon_piso3.json` actualizando el campo `"fuente": "medido"` y el nombre del responsable.
4. **Reconstrucción 3D:** Ejecutar `python3 tools/blender/build_environment.py` para sincronizar el gemelo digital con las medidas de campo.
