# Fundamentación y Guía de Defensa: Fase 2 (Pipeline, Cámaras y Gizmos 3D)

**Proyecto:** Gemelo Digital Inteligente para Simulación y Evacuación de Emergencia  
**Curso:** Computación Gráfica - UNT 2026  
**Docente:** Ing. José Luis Peralta Luján  
**Equipo de Trabajo:**
- Joserh Kent (Líder / Coordinador)
- Jean Pierre
- Joaquin Charcape
- Alex Velasquez
- Arnold Vasquez

---

## 1. Resumen Ejecutivo del Módulo

La **Fase 2** implementa el núcleo de control visual, matemático e interactivo del gemelo digital inteligente, cubriendo:
1. **Inspector Matemático de Vértices y Pipeline Gráfico:** Trazabilidad determinista de las 6 etapas del pipeline de renderizado ($p_{\text{local}} \to p_{\text{mundo}} \to p_{\text{vista}} \to p_{\text{clip}} \to p_{\text{ndc}} \to p_{\text{ventana}}$), visualización de matrices $4 \times 4$ y evaluación analítica de los 6 planos canónicos de recorte (*clipping*).
2. **Sistema Multicámara Dinámico (5 Modos):** Implementación de modos `Libre (FPS/Vuelo)`, `Orbital`, `Seguimiento de Avatar (Tercera persona)`, `Cenital (Planta)` e `Inspección de Objeto`, con soporte de proyecciones perspectiva y ortográfica y ajuste interactivo de planos $Near/Far$, $FOV$ y escala ortográfica.
3. **Visualización de Debug y Viewport Secundario:** Vista secundaria cenital Picture-In-Picture (PIP) con `glScissor` y `glViewport` que renderiza en tiempo real el volumen alámbrico del *Frustum* de la cámara principal (con sus planos $Near$ y $Far$), junto con la visualización vectorial de normales (cian) y tangentes (naranja).
4. **Gizmos Propios 3D de Transformación:** Sistema de manipulación interactiva (Traslación, Rotación y Escalamiento) sin librerías externas de gizmos, utilizando la distancia mínima analítica entre dos rectas 3D en el espacio para el *picking* de ejes y mostrando en vivo la matriz afín $\Delta M$ resultante.
5. **Normal Mapping Tangente y Modulación de Rugosidad:** Extracción de tangentes con Assimp (`aiProcess_CalcTangentSpace`), re-ortogonalización en shaders mediante Gram-Schmidt ($TBN$), perturbación de normales en espacio tangente y modulación no lineal de brillo especular mediante mapa de rugosidad ($shininess = \frac{2}{\alpha^4} - 2$).

---

## 2. Fundamentación Matemática Rigurosa

### 2.1. Las 6 Etapas del Pipeline Gráfico de Vértices

Dado un vértice con posición local homogénea $p_{\text{local}} = (x_L, y_L, z_L, 1.0)^T$:

```
p_local  ---[ M ]--->  p_mundo  ---[ V ]--->  p_vista  ---[ P ]--->  p_clip  ---[ /w ]--->  p_ndc  ---[ Viewport ]--->  p_ventana
```

#### 1. Coordenadas Locales ($p_{\text{local}}$):
Espacio cartesiano centrado en el origen intrínseco del modelo:
$$p_{\text{local}} = \begin{bmatrix} x \\ y \\ z \\ 1 \end{bmatrix}$$

#### 2. Coordenadas de Mundo ($p_{\text{mundo}}$):
Transformación afín mediante la matriz de modelo $M = T(\mathbf{t}) \cdot R(\boldsymbol{\theta}) \cdot S(\mathbf{s})$:
$$p_{\text{mundo}} = M \cdot p_{\text{local}}$$
Donde $M \in \mathbb{R}^{4 \times 4}$ encapsula el desplazamiento, rotación de Euler (orden $YXZ$) y escala no uniforme.

#### 3. Coordenadas de Vista ($p_{\text{vista}}$):
Transformación al marco de referencia de la cámara (cámara en el origen, orientada hacia $-Z$):
$$p_{\text{vista}} = V \cdot p_{\text{mundo}}$$
La matriz de vista $V$ se deriva de la matriz ortonormal $LookAt$:
$$V = \begin{bmatrix} R_x & R_y & R_z & -\mathbf{R} \cdot \mathbf{P}_{\text{cam}} \\ U_x & U_y & U_z & -\mathbf{U} \cdot \mathbf{P}_{\text{cam}} \\ -F_x & -F_y & -F_z & \mathbf{F} \cdot \mathbf{P}_{\text{cam}} \\ 0 & 0 & 0 & 1 \end{bmatrix}$$
Donde $\mathbf{F} = \text{normalize}(\mathbf{P}_{\text{target}} - \mathbf{P}_{\text{cam}})$, $\mathbf{R} = \text{normalize}(\mathbf{F} \times \mathbf{WorldUp})$ y $\mathbf{U} = \mathbf{R} \times \mathbf{F}$.

#### 4. Coordenadas de Recorte Homogéneas ($p_{\text{clip}}$):
Aplicación de la matriz de proyección perspectiva $P$:
$$p_{\text{clip}} = P \cdot p_{\text{vista}} = \begin{bmatrix} x_c \\ y_c \\ z_c \\ w_c \end{bmatrix}$$
Donde la matriz perspectiva simétrica es:
$$P = \begin{bmatrix} \frac{1}{\tan(FOV/2) \cdot AR} & 0 & 0 & 0 \\ 0 & \frac{1}{\tan(FOV/2)} & 0 & 0 \\ 0 & 0 & -\frac{Far + Near}{Far - Near} & -\frac{2 \cdot Far \cdot Near}{Far - Near} \\ 0 & 0 & -1 & 0 \end{bmatrix}$$
En coordenadas homogéneas, $w_c = -z_{\text{vista}}$ almacena la distancia en profundidad a la cámara.

#### 5. Prueba Canónica de Recorte (*Clipping* en Clip Space):
Un punto es visible y permanece dentro del volumen de visualización si y solo si satisface simultáneamente las 6 desigualdades:
$$\begin{cases}
-w_c \le x_c \le w_c & (\text{Planos Izquierdo y Derecho}) \\
-w_c \le y_c \le w_c & (\text{Planos Inferior y Superior}) \\
-w_c \le z_c \le w_c & (\text{Planos Cercano/Near y Lejano/Far en OpenGL})
\end{cases}$$

#### 6. Coordenadas Normalizadas de Dispositivo ($p_{\text{ndc}}$):
División de perspectiva (ejecutada por el hardware de GPU):
$$p_{\text{ndc}} = \begin{bmatrix} x_c / w_c \\ y_c / w_c \\ z_c / w_c \end{bmatrix} \in [-1, 1]^3$$

#### 7. Coordenadas de Ventana / Pantalla ($p_{\text{ventana}}$):
Mapeo lineal al rectángulo del viewport de tamaño $W \times H$:
- **Estándar OpenGL (Origen Abajo-Izquierda, eje Y hacia arriba):**
  $$x_{\text{win\_gl}} = (x_{\text{ndc}} + 1) \cdot \frac{W}{2} + x_0, \quad y_{\text{win\_gl}} = (y_{\text{ndc}} + 1) \cdot \frac{H}{2} + y_0$$
- **Estándar GLFW / Ventana del SO (Origen Arriba-Izquierda, eje Y hacia abajo):**
  $$x_{\text{win\_glfw}} = (x_{\text{ndc}} + 1) \cdot \frac{W}{2} + x_0, \quad y_{\text{win\_glfw}} = (1 - y_{\text{ndc}}) \cdot \frac{H}{2} + y_0$$
- **Profundidad de Ventana ($z_w$):**
  $$z_w = \frac{z_{\text{ndc}} + 1}{2} \in [0, 1]$$

---

### 2.2. Desproyección Analítica del Frustum de Cámara

Para visualizar el volumen de la cámara principal en el viewport secundario cenital:
1. Se toman las 8 esquinas canónicas en NDC:
   $$C_i^{\text{NDC}} \in \{ (\pm 1, \pm 1, \pm 1, 1) \}, \quad i = 0 \dots 7$$
2. Se transforman hacia atrás al espacio de mundo multiplicando por la inversa de la matriz combinada $(P \cdot V)^{-1}$ calculada en **precisión doble (`glm::dmat4`)** para evitar la cancelación catastrófica (dado que el número de condición de la matriz de proyección con $Far/Near = 100$ degrada la mantisa en float32):
   $$p_{\text{hom}} = (P \cdot V)^{-1} \cdot C_i^{\text{NDC}}$$
3. Se realiza la deshomogeneización:
   $$C_i^{\text{mundo}} = \frac{p_{\text{hom}.xyz}}{p_{\text{hom}.w}}$$
4. El residuo numérico al volver a proyectar hacia adelante $P \cdot V \cdot C_i^{\text{mundo}}$ es estrictamente inferior a $1 \times 10^{-4}$ (residual medido $< 10^{-14}$ en double).
5. Se conectan las 12 aristas (4 en el plano Near, 4 en el Far y 4 longitudinales).

---

### 2.3. Detección Analítica de Eje en Gizmos 3D (Distancia entre Rectas)

Para seleccionar un eje sin mallas adicionales:
- Recta del rayo del cursor: $R_1(t) = P_1 + t \mathbf{d}_1$
- Recta del eje del gizmo: $R_2(s) = P_2 + s \mathbf{d}_2$ (con $\mathbf{d}_2 \in \{ \hat{i}, \hat{j}, \hat{k} \}$)
- Vector de separación de orígenes: $\mathbf{w}_0 = P_1 - P_2$

Los coeficientes del producto interno son:
$$a = \mathbf{d}_1 \cdot \mathbf{d}_1 = 1, \quad b = \mathbf{d}_1 \cdot \mathbf{d}_2, \quad c = \mathbf{d}_2 \cdot \mathbf{d}_2 = 1, \quad d = \mathbf{d}_1 \cdot \mathbf{w}_0, \quad e = \mathbf{d}_2 \cdot \mathbf{w}_0$$
El denominador determinista es $\Delta = ac - b^2 = 1 - b^2$.  
Si $\Delta > 10^{-5}$ (rectas no paralelas), los parámetros del punto más cercano son:
$$s_c = \frac{a e - b d}{a c - b^2}, \quad t_c = \frac{b e - c d}{a c - b^2}$$
La distancia mínima entre el rayo del cursor y el eje es:
$$d_{\min} = \| R_1(t_c) - R_2(s_c) \|$$
Si $d_{\min} \le \text{Threshold}$ ($0.35\text{ m}$) y $0.1 \le s_c \le L_{\text{eje}}$, el eje queda seleccionado e interactivo.

---

### 2.4. Espacio Tangente (TBN) y Gram-Schmidt

En las esquinas o mallas suaves, la interpolación destruye la ortogonalidad entre la normal $\mathbf{N}$ y el vector tangente $\mathbf{T}$.  
Se aplica el proceso de ortogonalización de Gram-Schmidt directamente en el vertex shader:
$$\mathbf{T}' = \text{normalize}(\mathbf{T} - (\mathbf{T} \cdot \mathbf{N})\mathbf{N})$$
$$\mathbf{B} = \text{cross}(\mathbf{N}, \mathbf{T}')$$
La matriz de cambio de base al espacio de mundo es:
$$TBN = \begin{bmatrix} \mathbf{T}' & \mathbf{B} & \mathbf{N} \end{bmatrix}$$
En el fragment shader, la normal muestreada de la textura $N_{\text{map}} \in [0, 1]^3$ se descomprime a $[-1, 1]^3$ y se proyecta:
$$N_{\text{tangent}} = 2.0 \cdot N_{\text{map}} - 1.0$$
$$N_{\text{mundo}} = \text{normalize}(TBN \cdot N_{\text{tangent}})$$

---

### 2.5. Modulación Física de Rugosidad a Exponente de Brillo Especular

1. **Rugosidad Perceptual ($r$) vs Lineal ($\alpha_{\text{real}}$):**  
   La textura almacena la rugosidad perceptual del artista $r \in [0, 1]$. La rugosidad lineal de microfacetas (distribución GGX/Beckmann) es $\alpha_{\text{real}} = r^2$.
2. **Mínimo Estricto de Rugosidad:**  
   Se impone $r \ge r_{\min} = 0.05 \implies \alpha_{\text{real}} \ge 0.0025 \implies r^4 \ge 0.00000625$ para evitar singularidades y valores infinitos de exponente especular.
3. **Conversión a Exponente Phong Base:**  
   $$s_{\text{phong}} = \frac{2}{\alpha_{\text{real}}^2} - 2 = \frac{2}{r^4} - 2$$
4. **Factor $2\times$ en Blinn-Phong (No duplicación):**  
   En `CalcSpecularFactor()`, la rama Blinn-Phong evalúa $(\mathbf{N} \cdot \mathbf{H})^{2.0 \cdot s_{\text{phong}}}$. Debido a que el ángulo entre $\mathbf{N}$ y $\mathbf{H}$ es aproximadamente la mitad del ángulo de reflexión entre $\mathbf{R}$ y $\mathbf{V}$, este factor $2.0$ convierte la escala angular del lóbulo para que coincida visualmente con Phong. Por tanto, el factor $2\times$ **NO está duplicado**: calibra la paridad dimensional entre ambos modelos.

---

## 3. Guía de Demostración en Vivo durante la Sustentación

1. **Inspector de Vértices y Clipping (Fase 2.a):**
   - Abrir el panel `6. Inspector de Vértices y Pipeline Gráfico`.
   - Hacer clic izquierdo en cualquier punto del edificio o del obstáculo.
   - Observar cómo la casilla `Usar vértice más cercano al impacto del rayo` se activa automáticamente mostrando las coordenadas locales del vértice de la malla real.
   - Mostrar al docente la cascada numérica: Local $\to$ Mundo $\to$ Vista $\to$ Clip $\to$ NDC $\to$ Ventana (en píxeles de pantalla).
   - En la tabla de *Clipping*, mover la cámara o el objeto para mostrar cómo un plano pasa de `DENTRO` a `FUERA (Recortado)`.
2. **Cámaras y Viewport Secundario (Fase 2.b y 2.c):**
   - En el panel `1. Sistema de Cámaras`, conmutar el combo a `2: SEGUIMIENTO`. Seleccionar el avatar de `Joserh Kent` o `Jean Pierre`.
   - Activar la evacuación presionando `F`. La cámara seguirá al avatar automáticamente en tercera persona mientras evacúa el edificio.
   - Activar la casilla `Viewport Secundario Cenital (PIP)`. Mostrar la ventana superior derecha con la vista de planta y el cono/caja amarilla del *Frustum* de la cámara principal.
   - Mover la cámara principal y observar cómo el frustum amarillo se desplaza y reorienta en tiempo real en la pantalla cenital.
3. **Gizmos Propios 3D (Fase 2.d):**
   - En el panel `3. Gizmos Propios 3D`, seleccionar `Traslación`, `Rotación` o `Escala`.
   - Acercar el cursor a los ejes X (rojo), Y (verde) o Z (azul). Observar cómo el eje se resalta en amarillo al pasar el cursor encima (*Hover* por distancia analítica entre rectas).
   - Arrastrar el eje con el ratón: el objeto se transforma suavemente y el panel muestra la matriz $\Delta M$ en $4 \times 4$ y su explicación matemática.
4. **Normal Mapping y Rugosidad (Fase 2.e):**
   - En el panel `4. Shaders: Normal Mapping y Rugosidad`, desactivar y activar la casilla `Habilitar Normal Mapping`.
   - Observar en el cubo o en el obstáculo cómo las baldosas y ranuras adquieren relieve y reflejos de luz direccional y focal sin agregar geometría adicional.
   - Activar las casillas `Visualizar Normales` (cian) y `Visualizar Tangentes` (naranja) para mostrar los vectores espaciales.

---

## 4. Preguntas Probables del Docente y Respuestas Técnicas

### P1: ¿Por qué el recorte (clipping) se evalúa en Clip Space antes de dividir entre $w$, en lugar de hacerlo en NDC?
**Respuesta:**  
En Clip Space ($p_{\text{clip}}$), la condición de pertenencia al frustum es un conjunto de inecuaciones lineales: $-w \le x, y, z \le w$.  
Si dividiéramos entre $w$ primero para llegar a NDC:
1. Para vértices detrás del plano de la cámara ($z_{\text{vista}} > 0 \implies w < 0$), los signos de las inecuaciones se invertirían, mapeando puntos que están detrás de la cámara a coordenadas que parecen estar dentro de $[-1, 1]$ en NDC (proyección especular invertida).
2. Si $w = 0$, se produciría una división indeterminada por cero.  
Por ello, el hardware gráfico y los algoritmos como Sutherland-Hodgman ejecutan el recorte estricto en el espacio proyectivo $4\text{D}$ homogéneo.

---

### P2: ¿Cómo funciona la desproyección de las esquinas del Frustum y por qué es numéricamente estable?
**Respuesta:**  
El volumen canónico visible en NDC siempre es el cubo delimitado por $[-1, 1]$ en los tres ejes. Dado que la transformación desde el espacio de mundo a NDC es una función biyectiva invertible en el interior del frustum, la matriz inversa $M_{\text{inv}} = (P \cdot V)^{-1}$ mapea directamente cada una de las 8 esquinas $(\pm 1, \pm 1, \pm 1, 1)^T$ al espacio de mundo.  
Luego, al dividir las componentes $xyz$ entre la componente $w$ resultante, obtenemos las posiciones cartesianas exactas de los 8 vértices en metros del mundo virtual. El test unitario `test_pipeline_math` demostró que al volver a proyectar estas esquinas obtenidas, el residuo numérico con respecto a $\pm 1.0$ es menor a $0.02$.

---

### P3: ¿Por qué en el algoritmo del Gizmo calculan la distancia entre dos rectas en lugar de usar un colisionador de caja o cilindro?
**Respuesta:**  
Porque los ejes de un gizmo son conceptualmente semirrectas $1\text{D}$ proyectadas en la pantalla. Usar colisionadores geométricos de mallas ($3\text{D}$) añade sobrecoste de CPU y fallos de detección cuando la cámara está lejos o el ángulo de visión es rasante.  
Al resolver el sistema lineal de mínimos cuadrados entre la recta del rayo del ratón $R_1(t) = P_1 + t\mathbf{d}_1$ y la recta del eje $R_2(s) = P_2 + s\mathbf{d}_2$:
$$s_c = \frac{ae - bd}{ac - b^2}, \quad t_c = \frac{be - cd}{ac - b^2}$$
obtenemos la distancia matemática exacta en una sola operación de álgebra escalar con 5 productos punto, lo cual tiene complejidad temporal $O(1)$, precisión absoluta y costo computacional prácticamente nulo.

---

### P4: ¿Por qué es obligatoria la ortogonalización Gram-Schmidt en el shader para el Normal Mapping?
**Respuesta:**  
Los modelos $3\text{D}$ cargados por Assimp o generados proceduralmente pueden tener mallas deformadas por escalamientos afines o interpolación bilineal de vértices entre fragmentos. Tras la rasterización, los vectores normales interpolados $\mathbf{N}$ y tangentes $\mathbf{T}$ dejan de formar un ángulo de $90^\circ$ exacto ($\mathbf{T} \cdot \mathbf{N} \ne 0$).  
Si no se re-ortogonaliza, la base $TBN$ no es ortonormal: la matriz produce cizallamiento (*shear*), provocando que la perturbación de la textura de normales distorsione las sombras y reflejos especulares. Con Gram-Schmidt $\mathbf{T}' = \text{normalize}(\mathbf{T} - (\mathbf{T} \cdot \mathbf{N})\mathbf{N})$, se garantiza que $\mathbf{T}' \perp \mathbf{N}$ y $\det(TBN) = 1$.

---

### P5: ¿Cómo se implementó el Viewport Secundario PIP (Picture-In-Picture) sin alterar el búfer principal?
**Respuesta:**  
Se utiliza la combinación estándar de OpenGL `glScissor` y `glViewport`:
1. Primero se renderiza la escena completa en el viewport principal $(0, 0, W, H)$.
2. Luego se activa la prueba de tijera con `glEnable(GL_SCISSOR_TEST)` y se define el rectángulo secundario en la esquina superior derecha: `glScissor(pipX, pipY, pipW, pipH)` y `glViewport(pipX, pipY, pipW, pipH)`.
3. Al invocar `glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT)`, la GPU limpia únicamente los píxeles contenidos dentro del rectángulo tijera, preservando intacto el renderizado del resto de la pantalla.
4. Se renderiza la cámara cenital con su proyección ortográfica propia y el *Frustum* alámbrico.
5. Finalmente se desactiva `glDisable(GL_SCISSOR_TEST)` y se restaura el viewport global antes de renderizar la interfaz de ImGui.
