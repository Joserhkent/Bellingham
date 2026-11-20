# DOCUMENTO DE DEFENSA TÉCNICA - FASE 5
## MODELO DE FUERZAS SOCIALES Y SIMULACIÓN DE EVACUACIÓN DE MULTITUDES
**Proyecto:** Gemelo Digital Inteligente del Pabellón de Informática (UNT)  
**Curso:** Computación Gráfica Avanzada (2026)  
**Docente:** Ing. José Luis Peralta Luján  
**Equipo:** Joserh Kent (Líder), Jean Pierre, Joaquin Charcape, Alex Velasquez, Arnold Vasquez  
**Fecha:** Noviembre 2026  

---

### 1. Marco Teórico y Fundamentos Físico-Matemáticos

Para la simulación de evacuación ante emergencias del Pabellón de Informática de la UNT, se implementó en C++17 una formulación rigurosa del **Modelo de Fuerzas Sociales (Social Force Model - SFM)** propuesto originalmente por **Dirk Helbing y Péter Molnár (1995)** y perfeccionado para situaciones de pánico colectivo por **Dirk Helbing, Illés Farkas y Tamás Vicsek (2000)** en *Nature*.

Cada agente peatonal $i$ posee una masa $m_i$, un radio físico corporal $r_i$, una velocidad deseada $v_i^0$ y una dirección deseada $\mathbf{e}_i^0$ determinada en cada instante por el algoritmo de búsqueda de caminos óptimos **A\*** sobre el grafo tridimensional de evacuación del pabellón hacia la salida segura más próxima.

La aceleración de cada peatón se rige por la segunda ley de Newton:
$$m_i \frac{d\mathbf{v}_i}{dt} = \mathbf{f}_i^0 + \sum_{j \neq i} \mathbf{f}_{ij} + \sum_{W} \mathbf{f}_{iW}$$

#### 1.1 Fuerza de Impulso y Aceleración Hacia la Meta ($\mathbf{f}_i^0$)
Describe la tendencia del individuo a adaptar su velocidad real $\mathbf{v}_i$ a su velocidad preferida $v_i^0$ en la dirección $\mathbf{e}_i^0$:
$$\mathbf{f}_i^0 = m_i \frac{v_i^0 \mathbf{e}_i^0 - \mathbf{v}_i}{\tau_i}$$
donde $\tau_i \approx 0.5\text{ s}$ es el tiempo característico de relajación.

#### 1.2 Fuerza de Interacción entre Peatones ($\mathbf{f}_{ij}$)
Modela el distanciamiento interpersonal (espacio personal de proxémica de Hall) sumado a las fuerzas físicas directas en situaciones de alta aglomeración o pánico:
$$\mathbf{f}_{ij} = \left[ A_i \exp\left( \frac{r_{ij} - d_{ij}}{B_i} \right) w(\varphi) + k g(r_{ij} - d_{ij}) \right] \mathbf{n}_{ij} + \kappa g(r_{ij} - d_{ij}) \Delta v_{ji}^t \mathbf{t}_{ij}$$

* **Parámetros canónicos calibrados:**
  * $A_i = 2000.0\text{ N}$: Magnitud de repulsión socio-psicológica.
  * $B_i = 0.08\text{ m}$: Rango de decaimiento exponencial del espacio personal.
  * $r_{ij} = r_i + r_j$: Suma de radios corporales de ambos peatones.
  * $d_{ij} = \|\mathbf{x}_i - \mathbf{x}_j\|$: Distancia euclidiana entre centros de masa.
  * $\mathbf{n}_{ij} = (\mathbf{x}_i - \mathbf{x}_j) / d_{ij}$: Vector normal unitario dirigido de $j$ hacia $i$.
  * $g(x) = \max(0, x)$: Función de activación de contacto físico (cero si no hay solapamiento).
  * $k = 1.2 \times 10^5\text{ kg/s}^2$: Constante elástica de compresión corporal.
  * $\kappa = 2.4 \times 10^5\text{ kg/(m}\cdot\text{s)}$: Coeficiente de fricción tangencial resistiva ante deslizamiento relativo.
  * $\Delta v_{ji}^t = (\mathbf{v}_j - \mathbf{v}_i) \cdot \mathbf{t}_{ij}$: Velocidad tangencial relativa.
  * $\mathbf{t}_{ij} = (-n_{ij}^z, 0, n_{ij}^x)$: Vector tangencial ortogonal a $\mathbf{n}_{ij}$.

* **Anisotropía visual ($w(\varphi)$):**
  Los peatones reaccionan predominantemente a estímulos en su campo de visión frontal:
  $$w(\varphi) = \lambda + (1 - \lambda) \frac{1 + \cos\varphi}{2}$$
  con $\cos\varphi = -\mathbf{n}_{ij} \cdot \mathbf{e}_i^0$ y parámetro de anisotropía $\lambda = 0.5$.

#### 1.3 Fuerza Repulsiva de Muros y Obstáculos ($\mathbf{f}_{iW}$)
Garantiza que los peatones guarden una distancia de seguridad prudencial respecto a paredes, barandillas y esquinas:
$$\mathbf{f}_{iW} = \left[ A_W \exp\left( \frac{r_i - d_{iW}}{B_W} \right) + k g(r_i - d_{iW}) \right] \mathbf{n}_{iW} - \kappa g(r_i - d_{iW}) (\mathbf{v}_i \cdot \mathbf{t}_{iW}) \mathbf{t}_{iW}$$
donde $d_{iW}$ es la distancia al punto más cercano del obstáculo y $\mathbf{n}_{iW}$ es la normal exterior al muro.

---

### 2. Resolución Rígida de Colisiones Círculo-AABB (LearnOpenGL)

Para asegurar matemáticamente **cero penetración** de avatares en muros bajo empujes de multitud extrema o atascos en vanos de puertas, se complementó el campo continuo de fuerzas con el algoritmo de resolución de colisiones círculo-AABB de LearnOpenGL (*In-Practice/2D-Game/Collisions/Collision-resolution*):

1. **Punto más cercano en la AABB:**
   $$\mathbf{p}_{\text{closest}} = \text{clamp}(\mathbf{c}_i, \text{AABB}_{\min}, \text{AABB}_{\max})$$
2. **Vector de penetración:**
   $$\mathbf{d} = \mathbf{c}_i - \mathbf{p}_{\text{closest}}$$
3. **Corrección de posición y anulación de velocidad normal:**
   Si $\|\mathbf{d}\| < r_i$, la penetración es $\delta = r_i - \|\mathbf{d}\|$. Si el centro está dentro del AABB, $\delta = m + r_i$ donde $m$ es la distancia a la cara más cercana.
   $$\mathbf{x}_i \leftarrow \mathbf{x}_i + \mathbf{n} \cdot \delta$$
   $$\mathbf{v}_i \leftarrow \mathbf{v}_i - \min(0, \mathbf{v}_i \cdot \mathbf{n}) \mathbf{n}$$
   Este procedimiento anula cualquier velocidad hacia adentro del muro sin alterar la componente tangencial de escape, impidiendo atravesamientos residuales.

---

### 3. Perfiles de Movilidad y Modelado de la Multitud

El sistema simula simultáneamente a los **5 integrantes del equipo** más una población configurable de **$N \in [15, 60]$ agentes de fondo** (40 agentes por defecto en el Pabellón):

| Perfil | Proporción | Velocidad Deseada $v_i^0$ | Radio Corporal $r_i$ | Tiempo de Reacción $\tau_{\text{react}}$ | Coloración HUD / 3D |
| :--- | :---: | :---: | :---: | :---: | :---: |
| **NORMAL** (Estudiantes / Docentes) | 80% - 85% | $1.20 - 1.45\text{ m/s}$ | $0.25\text{ m}$ | $0.4 - 2.5\text{ s}$ | Cian / Azul (`#33A6D9`) |
| **REDUCED** (Movilidad Reducida / Lesionados) | 15% - 20% | $0.60 - 0.75\text{ m/s}$ | $0.35\text{ m}$ | $1.8 - 4.2\text{ s}$ | Ámbar / Naranja (`#F27A26`) |
| **INTEGRANTES** (5 Líderes con skinning GLB) | 5 agentes | $2.60 - 3.20\text{ m/s}$ | $0.25\text{ m}$ | $0.4 - 2.2\text{ s}$ | Colores individuales de equipo |

---

### 4. Métricas en Tiempo Real y Cálculo Dinámico de Riesgo ($R_i$)

Para priorizar las labores de asistencia y triaje en el gemelo digital, cada agente calcula en cada frame un puntaje de riesgo normalizado $R_i \in [0, 100]$:

$$R_i = w_d \left( \frac{D_i}{D_{\max}} \right) \cdot 40 + w_c \left( \frac{C_i}{C_{\max}} \right) \cdot 30 + P_{\text{mov}} + P_{\text{trap}}$$

* **Componentes:**
  * **Distancia a salida segura ($D_i$):** Ponderación 40% (distancia geodésica restante hacia la planta baja exterior).
  * **Densidad local / Congestión ($C_i$):** Ponderación 30% (número de peatones vecinos a menos de $1.5\text{ m}$).
  * **Penalización por movilidad reducida ($P_{\text{mov}}$):** $+20\text{ puntos}$ si el perfil es `REDUCED`.
  * **Penalización por estancamiento / atrapamiento ($P_{\text{trap}}$):** $+10\text{ puntos}$ si el agente está atrapado.
* **Detección de Peatones Atrapados:**
  Un agente se cataloga como `isTrapped = true` si su distancia a la salida es $> 1.0\text{ m}$ y su velocidad real permanece inferior a $0.08\text{ m/s}$ durante más de $3.0\text{ segundos}$ continuos debido a cuellos de botella en puertas o escaleras.

---

### 5. Estabilidad Numérica y Desacoplamiento de Frecuencia

Para evitar inestabilidades o explosiones de fuerza típicas de la integración de Euler explícita bajo altas densidades, la simulación física se ejecuta con un **paso temporal fijo desacoplado** ($\Delta t = 0.02\text{ s}$, 50 Hz), ejecutando sub-pasos según el acumulador del framerate de renderizado:
* Límite de velocidad en pánico acotado a $1.35 \times v_i^0$.
* Verificación estricta de finitud ($\text{isnan} = 0, \text{isinf} = 0$) en todas las coordenadas y velocidades.

---

### 6. Referencias Bibliográficas Oficiales para la Sustentación

1. **Helbing, D., & Molnár, P. (1995).** *Social force model for pedestrian dynamics.* Physical Review E, 51(5), 4282–4286.
2. **Helbing, D., Farkas, I., & Vicsek, T. (2000).** *Simulating dynamical features of escape panic.* Nature, 407(6803), 487–490.
3. **De Vries, J. (2020).** *LearnOpenGL: Breakout Collisions & Collision Resolution.* https://learnopengl.com/In-Practice/2D-Game/Collisions/Collision-resolution
4. **Van den Berg, J., Guy, S. J., Lin, M., & Manocha, D. (2011).** *Reciprocal n-body Collision Avoidance.* Robotics Research, Springer, 3–19. (Consultado como referencia analítica).
