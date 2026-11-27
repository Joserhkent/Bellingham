# GUÍA DE DEFENSA: FASE 1 (CIERRE DE ETAPAS 5 Y 6)

**Proyecto:** Gemelo Digital Inteligente para Simulación y Evacuación de Emergencia  
**Asignatura:** Computación Gráfica (2026)  
**Docente:** Ing. José Luis Peralta Luján  
**Equipo de Desarrollo:**  
1. Joserh Kent (Líder / Coordinador de Arquitectura Gráfica)
2. Jean Pierre
3. Joaquin Charcape
4. Alex Velasquez
5. Arnold Vasquez

---

## 1. Qué Hace Este Módulo

La **Fase 1** consolida la robustez geométrica, lumínica y de navegación del motor gráfico:

1. **Atenuación Física Calibrada para 25 Metros:** Modela la dispersión lumínica realista de las fuentes artificiales interiores con decaimiento cuadrático y ventana suave de 4º orden para evitar fugas irreales a través de paredes.
2. **Selección Geométrica en Dos Fases (Ray Casting de Alta Precisión):**
   - *Fase Ancha (Broad-Phase):* Descarte rápido mediante AABB con el método de losas (Slab Method).
   - *Fase Estrecha (Narrow-Phase):* Intersección analítica triángulo por triángulo mediante Möller-Trumbore sobre la geometría real del modelo cargado vía Assimp. Resuelve falsos positivos donde el obstáculo está contenido geométricamente dentro del AABB envolvente del edificio.
3. **Proyección Planar por Eje Dominante:** Generación automática de coordenadas UV sin costuras visibles proyectando sobre el plano perpendicular a la normal dominante del vértice ($\max(|N_x|, |N_y|, |N_z|)$).
4. **Normales Duras Arquitectónicas:** Configuración de ángulo de suavizado máximo a $60^\circ$ en Assimp (`AI_CONFIG_PP_GSN_MAX_SMOOTHING_ANGLE`) para mantener bordes nítidos en esquinas de muros sin sombreados curvados espurios.
5. **Arreglo de $N$ Luces Puntuales Dinámicas:** Bucle en `model.frag` que acumula la iluminación ambiente, difusa y especular de luminarias distribuidas por sala con radio de influencia estricto.
6. **Visualización y Validación del Grafo de Navegación 3D:** Renderizado de líneas directas con codificación cromática (verde = ruta activa, rojo = arista bloqueada, gris = libre) con alternancia mediante checkbox en ImGui. Validación topológica automática disparando rayos a $y = 1.0\text{ m}$ contra las paredes para certificar si una arista atraviesa muros.
7. **Bloqueo por Gálibo y Suma de Minkowski:** Detección de estrangulamiento de pasillos inflando el AABB del obstáculo con el radio del avatar ($r = 0.35\text{ m}$) y contrastándolo contra el ancho libre útil del corredor ($2.0\text{ m}$).
8. **Replanificación Dinámica A\* en Marcha:** Inyección de un nodo temporal en la posición continua del avatar sin reinicios bruscos ante cambios en el conjunto de aristas bloqueadas.
9. **Simulación de Multitud (5 Avatares en Cápsulas 3D):** Representación visual de los 5 integrantes con mallas de cápsula procedurales, salidas asignadas diferenciadas (Salida Este vs Salida Oeste), velocidades y retardos de reacción individuales, y contador en tiempo real "Evacuados: X / 5".
10. **Máquina de Estados de Emergencia:** Transición formal `Normal` $\to$ `Alerta` (estrobo $\le 2\text{ Hz}$) $\to$ `Evacuacion` $\to$ `Completada` activable con tecla `F` o panel ImGui.
11. **Máquina de Estados de Navegación del Ratón (`NavMode`):** Transiciones sin saltos angulares (`Idle`, `Look`, `Orbit`, `Pan`, `FPS`) con aislamiento total de clics sobre la interfaz Dear ImGui y recuperación limpia ante pérdida de foco (Alt-Tab).

---

## 2. Fundamento Matemático para la Sustentación

### A. Atenuación Cuadrática con Ventana Suave (Windowed Falloff)
El factor de atenuación clásico de punto de luz viene dado por:
$$I_{\text{att}}(d) = \frac{1}{k_c + k_l \cdot d + k_q \cdot d^2}$$

Para un alcance deseado de $d_{\max} = 25.0\text{ m}$, con $k_c = 1.0$, $k_l = 0.18$ y $k_q = 0.128$:
$$\text{Denominador} = 1.0 + 0.18 \times 25 + 0.128 \times (25)^2 = 1.0 + 4.5 + 80.0 = 85.5$$
$$I_{\text{att}}(25) = \frac{1}{85.5} \approx 0.011696 \approx 1.17\% \approx 1\%$$

Para garantizar que a $d \ge r$ la energía lumínica sea **estrictamente cero** y se evite fuga a salas adyacentes sin artefactos de corte duro, se multiplica por una función ventana cuártica:
$$W(d, r) = \left[\text{clamp}\left(1 - \left(\frac{d}{r}\right)^4, 0, 1\right)\right]^2$$
$$\text{Atenuación Final} = I_{\text{att}}(d) \cdot W(d, r)$$

### B. Algoritmo Möller-Trumbore (Intersección Rayo-Triángulo)
Dado un rayo $\vec{R}(t) = \vec{O} + t \vec{D}$ y un triángulo de vértices $(V_0, V_1, V_2)$:
1. Se definen las aristas: $\vec{E}_1 = V_1 - V_0$, $\vec{E}_2 = V_2 - V_0$.
2. Vector ortogonal: $\vec{P} = \vec{D} \times \vec{E}_2$.
3. Determinante de la transformación: $\det = \vec{E}_1 \cdot \vec{P}$. Si $|\det| < 10^{-7}$, el rayo es coplanar al triángulo y se descarta.
4. Coordenadas baricéntricas:
   $$\vec{T} = \vec{O} - V_0, \quad u = \frac{\vec{T} \cdot \vec{P}}{\det}, \quad \text{si } u \notin [0, 1] \implies \text{descarte}$$
   $$\vec{Q} = \vec{T} \times \vec{E}_1, \quad v = \frac{\vec{D} \cdot \vec{Q}}{\det}, \quad \text{si } v < 0 \text{ o } (u + v) > 1 \implies \text{descarte}$$
5. Parámetro de distancia:
   $$t = \frac{\vec{E}_2 \cdot \vec{Q}}{\det}, \quad \text{si } t > 0 \implies \text{impacto en } \vec{P}_{\text{hit}} = \vec{O} + t \vec{D}$$

### C. Desproyección de Coordenadas de Pantalla a Rayo en Espacio Mundo
A partir de la posición del cursor $(x_{\text{win}}, y_{\text{win}})$ en la ventana del sistema operativo:
$$x_{\text{ndc}} = \frac{2 x_{\text{win}}}{W_{\text{win}}} - 1, \quad y_{\text{ndc}} = 1 - \frac{2 y_{\text{win}}}{H_{\text{win}}}$$

Aplicando la matriz inversa de la cámara $M_{\text{inv}} = (P \cdot V)^{-1}$:
$$\vec{P}_{\text{near}} = M_{\text{inv}} \begin{pmatrix} x_{\text{ndc}} \\ y_{\text{ndc}} \\ -1 \\ 1 \end{pmatrix}, \quad \vec{P}_{\text{far}} = M_{\text{inv}} \begin{pmatrix} x_{\text{ndc}} \\ y_{\text{ndc}} \\ 1 \\ 1 \end{pmatrix}$$
Normalizando las coordenadas homogéneas ($p / w$), el rayo resultante es:
$$\vec{O}_{\text{mundo}} = \vec{P}_{\text{near}}, \quad \vec{D}_{\text{mundo}} = \text{normalize}(\vec{P}_{\text{far}} - \vec{P}_{\text{near}})$$

### D. Algoritmo A\* (A-Star) y Heurística Admisible
Para encontrar el camino óptimo entre el nodo origen $s$ y el nodo destino $g$:
$$f(n) = g(n) + h(n)$$
- $g(n)$: Costo real acumulado desde $s$ hasta $n$ (distancia euclidiana recorrida).
- $h(n) = \|\vec{P}_n - \vec{P}_g\|_2$: Heurística euclidiana en $\mathbb{R}^3$. Al ser la distancia en línea recta, $h(n) \le c^*(n, g)$, garantizando que la heurística es **admisible** y **consistente**, asegurando que A\* siempre encuentra el camino de longitud mínima.

### E. Gálibo Transversal e Inflado de Minkowski
La interacción avatar-obstáculo se modela tratando el avatar como una esfera de radio $r_{\text{av}} = 0.35\text{ m}$. El espacio de configuración prohibido $\mathcal{C}_{\text{obs}}$ se obtiene mediante la suma de Minkowski:
$$\mathcal{C}_{\text{obs}} = \text{AABB}_{\text{obs}} \oplus \mathcal{B}(r_{\text{av}})$$
Donde la caja delimitadora inflada es:
$$\text{AABB}_{\text{inflado}} = [\vec{\min}_{\text{obs}} - \vec{r}_{\text{av}}, \; \vec{\max}_{\text{obs}} + \vec{r}_{\text{av}}]$$
El ancho libre remanente en el pasillo es $w_{\text{libre}} = w_{\text{corredor}} - \Delta x_{\text{obs}}$. Si $w_{\text{libre}} < 2 \cdot r_{\text{av}} = 0.70\text{ m}$, el paso queda completamente bloqueado.

---

## 3. Demostración en Vivo para el Docente

| Acción | Control | Efecto Observable en Pantalla |
|---|---|---|
| **Ciclar Estados de Emergencia** | Tecla `F` | Normal $\to$ Alerta (luz roja estroboscópica a 1.5 Hz) $\to$ Evacuación (avatares inician marcha) $\to$ Normal |
| **Alternar Cámara FPS / Inspección** | Tecla `TAB` | Entra a modo FPS (cursor bloqueado al centro con mira cruzada). Al presionar TAB de nuevo, libera el cursor a modo libre |
| **Cancelar Acción o Modo** | Tecla `Esc` | Sale de modo FPS, Orbit o Look hacia Idle. **No cierra** la ventana |
| **Selección con Ray Casting** | Clic Izquierdo | Clic en un objeto lo resalta con halo dorado y muestra sus coordenadas de impacto en consola |
| **Orbitar Escena 3D** | Arrastrar Izq. (> 4 px) | Orbita alrededor del centro de la escena o del objeto seleccionado. Al soltar el clic, **no** dispara selección accidental |
| **Orientar Cámara (Look)** | Clic Derecho (Mantener) | Vira el ángulo de visión libremente sin saltos angulares |
| **Conmutar Sombreado** | Tecla `M` | Cambia en tiempo real entre Phong clásico y Blinn-Phong |
| **Toggle de Grafo 3D** | Checkbox en ImGui | Muestra u oculta las aristas tridimensionales (verde/rojo/gris) |
| **Reinicio de Simulación** | Botón en ImGui | Regresa a los 5 avatares a sus posiciones iniciales de origen |

---

## 4. Preguntas Probables del Docente y Respuestas para el Grupo

### P1: ¿Por qué no basta con usar el AABB para seleccionar objetos dentro del edificio?
**Respuesta:**  
"Porque el AABB de un edificio envuelve todo su volumen cúbico exterior, incluyendo el aire y los pasillos de su interior. Si sólo usáramos la intersección Ray-AABB, cualquier clic hacia un obstáculo o mueble ubicado dentro del edificio chocaría primero contra la 'caja' imaginaria del edificio en $t \approx 2.5\text{ m}$, impidiendo seleccionar el obstáculo que está en $t \approx 3.8\text{ m}$. Por eso diseñamos una arquitectura en dos fases: el AABB descarta objetos lejanos (Broad-Phase), pero la selección final se resuelve analíticamente evaluando cada triángulo mediante Möller-Trumbore (Narrow-Phase). El objeto que tiene el triángulo impactado con el menor $t > 0$ es el que gana legítimamente la selección."

### P2: ¿Cómo calcularon los valores $k_l=0.18$ y $k_q=0.128$ para la atenuación?
**Respuesta:**  
"En la ecuación cuadrática de atenuación estándar $I(d) = I_0 / (k_c + k_l d + k_q d^2)$, fijamos $k_c = 1.0$ para que a distancia cero la intensidad sea el 100%. Para un alcance útil de $25\text{ m}$ (donde el ojo humano percibe la luz como extinguida a $\approx 1\%$), el denominador debe ser aproximadamente 100. Evaluando con $k_l = 0.18$ y $k_q = 0.128$ a $d = 25\text{ m}$, obtenemos $1.0 + 0.18(25) + 0.128(625) = 1.0 + 4.5 + 80.0 = 85.5$, lo que produce una intensidad residual de $1 / 85.5 \approx 1.17\%$, cumpliendo el decaimiento físico de la ley inversa del cuadrado sin provocar saturación en distancias intermedias."

### P3: ¿Por qué usan una ventana suave además de la atenuación cuadrática en el fragment shader?
**Respuesta:**  
"La fórmula matemática de atenuación $1/d^2$ tiene una asíntota y nunca llega exactamente a cero; a $30\text{ m}$ o $40\text{ m}$ aún tiene valores residuales pequeños. En un motor de videojuegos o gemelo digital, si cortáramos la luz abruptamente con un `if (distance > radius) return 0;`, veríamos un círculo de luz con bordes cortados en las paredes. Para resolverlo sin artefactos, multiplicamos por la función ventana cuártica $W(d, r) = \text{clamp}(1 - (d/r)^4, 0, 1)^2$, que iguala a 1 cerca del origen y converge suavemente a cero de forma tangencial exactamente en el radio límite $r$."

### P4: ¿Por qué la heurística euclidiana garantiza que A\* sea óptimo?
**Respuesta:**  
"El algoritmo A\* garantiza encontrar el camino más corto si la función heurística $h(n)$ es admisible, es decir, si nunca sobreestima el costo real para llegar al objetivo ($h(n) \le c^*(n, \text{meta})$). En un entorno tridimensional euclidiano, la distancia en línea recta entre dos puntos es la distancia geométrica mínima posible por la desigualdad triangular. Como ninguna ruta física puede ser más corta que la línea recta, la heurística euclidiana es estrictamente admisible y consistente, lo que garantiza la optimalidad del camino sin explorar nodos innecesarios."

### P5: ¿Cómo evitan que la cámara dé un salto brusco al entrar en modo orbital o de mira?
**Respuesta:**  
"Cada vez que la máquina de estados `NavMode` conmuta de modo (por ejemplo, de `Idle` a `Look` o a `FPS`), activa la bandera booleana `firstMouse = true`. En el callback de movimiento del ratón (`mouse_callback`), si `firstMouse` es verdadero, el motor simplemente sincroniza las variables `lastX = x` y `lastY = y`, y retorna inmediatamente sin llamar a `camera.processMouseMovement(dx, dy)`. Con esto, el delta del primer fotograma tras la transición es estrictamente $(0, 0)$, eliminando cualquier salto angular abrupto."
