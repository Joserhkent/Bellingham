# Guía de Defensa: Fase 3c - Colisiones Físicas, Escaleras 3D y Humanoides Personalizados

**Asignatura:** Computación Gráfica (2026)  
**Profesor:** Ing. José Luis Peralta Luján  
**Equipo:** Joserh Kent (Líder), Jean Pierre, Joaquin Charcape, Alex Velasquez, Arnold Vasquez  
**Módulo:** `core/PlayerCollision.h`, `tools/blender/build_environment.py`, `tools/blender/build_humanoid.py`, `nav/Avatar.h/cpp`

---

## 1. ¿Qué hace este módulo?

1. **Controlador Físico de Jugador (`PlayerCollision`):**
   - Resuelve el movimiento en primera persona (FPS) evitando atravesar los 212 muros, columnas y divisiones del Pabellón de Informática UNT.
   - Aplica **deslizamiento de paredes (Wall Sliding)** continuo para que el usuario no se quede trabado al chocar en ángulo.
   - Aplica **ground & stair snapping** vertical para subir peldaños de escalera automáticamente.
   - Soporta modo Noclip instantáneo con la tecla **`V`**.

2. **Escaleras 3D Escalonadas con Señalización de Seguridad:**
   - Sustituye las rampas planas por tramos con **8 peldaños individuales** modelados con huella de granito ($0.28\text{ m}$), contrahuella ($0.1875\text{ m}$), bordes amarillos reflectantes de alta visibilidad (`Mat_Escaleras_Borde`, `#FFCC00`) y barandillas metálicas de protección (`Mat_Barandilla`).

3. **Humanoides Anatómicos 3D Personalizados:**
   - Modela y carga mallas anatómicas con rostro (ojos, esclerótica, pupilas, cejas, nariz, boca, orejas), cabello estilizado, torso, brazos, cinturón con hebilla plateada, pantalones y zapatillas deportivas.
   - Asigna colores y ropa distintiva a cada uno de los 5 integrantes del grupo.

4. **Experiencia de Usuario Limpia (FPS):**
   - Oculta por defecto las cajas AABB amarillas y la selección de entidades en modo FPS para que la cámara no sufra de obstrucciones visuales. Se puede alternar con `F2`.

---

## 2. Fundamentos Matemáticos y Algorítmicos

### A. Detección y Deslizamiento de Paredes (Wall Sliding)
Sea $\mathbf{p}_t$ la posición actual del jugador, $\Delta \mathbf{p} = \mathbf{v} \cdot \Delta t$ el vector de desplazamiento deseado, y un cilindro envolvente aproximado por un AABB del jugador de radio $r = 0.35\text{ m}$:
$$\text{AABB}_{\text{player}}(\mathbf{p}) = [\mathbf{p}_x - r, \mathbf{p}_x + r] \times [\mathbf{p}_y, \mathbf{p}_y + h] \times [\mathbf{p}_z - r, \mathbf{p}_z + r]$$
Para permitir el deslizamiento continuo a lo largo de una pared orientada arbitrariamente sobre los ejes coordenados del edificio, se evalúa el desacoplamiento ortogonal:
1. **Paso en X:** $\mathbf{p}'_x = \mathbf{p}_x + \Delta \mathbf{p}_x$. Se comprueba intersección contra los $N$ colliders:
   $$\text{AABB}_{\text{player}}(\mathbf{p}'_x, \mathbf{p}_y, \mathbf{p}_z) \cap \text{AABB}_i \neq \emptyset \implies \mathbf{p}'_x = \mathbf{p}_x \quad (\text{velocidad en } X \text{ anulada})$$
2. **Paso en Z:** $\mathbf{p}'_z = \mathbf{p}_z + \Delta \mathbf{p}_z$.
   $$\text{AABB}_{\text{player}}(\mathbf{p}'_x, \mathbf{p}_y, \mathbf{p}'_z) \cap \text{AABB}_i \neq \emptyset \implies \mathbf{p}'_z = \mathbf{p}_z \quad (\text{velocidad en } Z \text{ anulada})$$
Esto garantiza matemáticamente que si el usuario camina hacia una pared con ángulo $\theta$, el componente perpendicular se disipa y el componente tangencial $\mathbf{v}_{\parallel} = \mathbf{v} - (\mathbf{v} \cdot \hat{\mathbf{n}})\hat{\mathbf{n}}$ desliza al jugador con fluidez absoluta.

### B. Detección de Suelo y Peldaños (Ray Snapping)
Para la elevación vertical:
$$y_{\text{target}} = \max_{i \in \text{Suelos/Peldaños}} \{ \text{AABB}_i.\max.y \mid \mathbf{p}_x, \mathbf{p}_z \in \text{AABB}_i \}$$
Si $0 \le y_{\text{target}} - \mathbf{p}_y \le h_{\text{step\_max}} = 0.35\text{ m}$, el jugador sube suavemente el escalón por interpolación continua.

---

## 3. Preguntas Típicas del Docente y Cómo Responderlas

### P1: "¿Por qué no usaron una librería externa de físicas como Bullet o PhysX?"
**Respuesta del Grupo:**
> *"Optamos por programar nuestro propio motor de colisiones AABB ortogonales desacopladas en C++17 puro para cumplir rigurosamente con los objetivos formativos del curso de Computación Gráfica. Al ser la geometría del pabellón un sistema ortogonal alineado en sus ejes principales, la resolución desacoplada en $X$ y $Z$ tiene complejidad $O(N)$ ultrarrápida (menos de $0.05\text{ ms}$ por cuadro para los 212 volúmenes) y permite un control determinista de la cámara en primera persona sin overhead ni dependencias pesadas innecesarias."*

### P2: "¿Cómo evitan que el avatar o la cámara atraviesen las paredes en las esquinas?"
**Respuesta del Grupo:**
> *"Evaluamos la colisión considerando el radio del jugador ($0.35\text{ m}$) alrededor de su centro. En una esquina cóncava, al probar el movimiento en $X$ se detecta solapamiento con el muro frontal y se anula $\Delta x$; al probar inmediatamente el movimiento en $Z$ se detecta solapamiento con el muro lateral y se anula $\Delta z$. Ambas componentes quedan bloqueadas, impidiendo que el jugador se cuele por la esquina."*

### P3: "¿Cómo están modelados los personajes y cómo se diferencian?"
**Respuesta del Grupo:**
> *"Desarrollamos un generador procedural en Blender (`build_humanoid.py`) que ensambla mallas anatómicas con 23 submallas y materiales diferenciados (ojos, pupila, piel, cabello esculpido, camisa, pantalón, cinturón con hebilla y zapatillas con suela). En tiempo de ejecución, la clase `Avatar` consulta un mapa global de mallas cargadas con Assimp y asocia a cada uno de los 5 integrantes su respectivo archivo OBJ (`humanoid_joserh`, `humanoid_jean`, `humanoid_joaquin`, etc.) con su colorimetría de uniforme representativa."*

---

## 4. Modificaciones en Vivo para la Demostración

- **Desactivar/Activar colisiones en vivo:** Presionar la tecla **`V`** en cualquier momento para entrar en modo Noclip y atravesar los muros, o volver a activar la física de colisión.
- **Visualizar volúmenes de colisión:** Presionar **`F2`** para dibujar los cuadros wireframe en pantalla.
- **Saltar a cualquier piso:** Teclas **`1`** (Planta Baja), **`2`** (Segundo Piso), **`3`** (Tercer Piso), **`4`** (Panorámica exterior).
- **Simular Evacuación:** Tecla **`B`** para ordenar la evacuación A* del equipo.
