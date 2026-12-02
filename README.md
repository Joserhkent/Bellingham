# Gemelo Digital - Motor Gráfico 3D (OpenGL 3.3 Core)

Para ejecutar, ensayar la sustentación y localizar los archivos de esta versión, consulta la [guía de entrega](docs/ENTREGA.md). Los resultados de las corridas actuales están en el [informe experimental](docs/INFORME_EXPERIMENTAL_ENTREGA.md).

Proyecto universitario para la asignatura de **Computación Gráfica** (Universidad Nacional de Trujillo, 2026).
- **Docente:** Ing. José Luis Peralta Luján
- **Equipo de Desarrollo:**
  1. Joserh Kent (Líder de Proyecto)
  2. Jean Pierre
  3. Joaquin Charcape
  4. Alex Velasquez
  5. Arnold Vasquez
- **Tecnologías:** C++17, OpenGL 3.3 Core, GLSL 330 core, GLFW 3.4, GLAD 2, GLM, Assimp, Dear ImGui, stb_image.

---

## 1. Arquitectura Modular del Motor

El motor está estructurado en capas independientes sin dependencias circulares:

```
grafiK/
├── CMakeLists.txt                # Configuración de compilación con C++17 y dependencias
├── Makefile                      # Atajo para compilar y ejecutar ('make run')
├── run.sh                        # Script de compilación y ejecución rápida en 1 paso
├── .gitignore                    # Filtro de artefactos temporales y compilados
├── README.md                     # Documentación técnica y sustentación
├── assets/                       # Modelos 3D y texturas
│   └── models/
│       ├── pabellon_informatica_p3.obj # Edificio real UNT: 3 niveles transitables, 3403 objetos (206k tris)
│       ├── Facultad_UNT.blend          # Modelo 3D maestro Blender 5.2.1 LTS
│       └── obstacle.obj                # Modelo 3D de caja de emergencia / obstáculo dinámico
├── docs/                         # Documentación viva del proyecto
│   ├── CHECKLIST.md              # Matriz de trazabilidad y requisitos del enunciado
│   ├── BITACORA_IA.md            # Registro cronológico de iteraciones y modificaciones
│   ├── DEPENDENCIAS.md           # Justificación y licencias de cada biblioteca
│   └── defensa/
│       └── fase1_cierre_etapas5_6.md # Guía matemática y conceptual para la sustentación
├── external/
│   ├── glad/                     # Loader GLAD 2 para OpenGL 3.3 Core (gl.h, gl.c)
│   └── imgui/                    # Backends GLFW y OpenGL3 para Dear ImGui
├── screenshots/                  # Evidencias visuales reales generadas desde el framebuffer
├── shaders/
│   ├── model.vert / .frag        # Shaders con Phong/Blinn-Phong, N luces y sombras PCF
│   ├── line.vert / .frag         # Shaders para cajas envolventes (AABB) y grafo de navegación 3D
│   └── shadow_depth.vert / .frag # Pase de profundidad de sombras dinámicas (FBO 2048x2048)
├── src/
│   ├── core/
│   │   ├── Shader.h / .cpp       # Compilación, enlace y uniforms GLSL
│   │   ├── Camera.h / .cpp       # Cámara 3D (LookAt, Proyecciones, reset, NavMode)
│   │   ├── Transform.h / .cpp    # Matriz Model (Traslación, Rotación, Escala)
│   │   ├── CubeMesh.h / .cpp     # Malla 3D de cubo canónico
│   │   ├── CapsuleMesh.h / .cpp  # Malla 3D procedural de cápsula (cuerpo y tapas semiesféricas)
│   │   ├── Mesh.h / .cpp         # Malla GPU (VAO, VBO, EBO, AABB local e intersección MT)
│   │   ├── Model.h / .cpp        # Cargador Assimp con normales duras a 60° y proyección planar por eje dominante
│   │   ├── Entity.h / .cpp       # Objeto de escena con selección en dos fases
│   │   ├── AABB.h                # Caja delimitadora alineada con ejes (Slab Method)
│   │   ├── Ray.h                 # Estructura de rayo 3D y desproyección de pantalla a mundo
│   │   ├── AABBRenderer.h / .cpp # Renderizador alámbrico de cajas delimitadoras en 3D
│   │   ├── Light.h               # Modelos lumínicos con atenuación para 25 m y estados de emergencia
│   │   ├── ShadowMap.h / .cpp    # FBO y textura de profundidad para Shadow Mapping
│   │   ├── TextureGenerator.h / .cpp # Generador de patrones difusos y especulares procedimentales
│   │   └── stb_image.cpp         # Implementación de decodificación de texturas
│   ├── nav/
│   │   ├── NavMesh.h / .cpp      # Malla de navegación horneada en Blender, A* y replanificación
│   │   └── Avatar.h / .cpp       # 5 integrantes (GLB del equipo, esqueleto y visemas): sentarse, control manual
│   ├── sim/
│   │   ├── CrowdSimulator.h/.cpp # Fuerzas sociales, escenarios, incendio/sismo/obstáculo en cualquier punto
│   │   └── CrowdRenderer.h/.cpp  # Multitud con cuerpos humanoides animados (no cápsulas)
│   ├── ui/
│   │   └── Inspector.h / .cpp    # Interfaz gráfica inmediata (Dear ImGui)
│   └── main.cpp                  # Ciclo principal, máquina de estados NavMode y simulación
└── tests/
    ├── test_raycast_precision.cpp# Test automatizado de selección por Möller-Trumbore y espacio vacío
    ├── test_navmode.cpp          # Test automatizado de los 8 escenarios de control del ratón
    └── generate_screenshots.cpp  # Generador automatizado de capturas de pantalla reales en PNG
```

---

## 2. Requisitos y Dependencias del Sistema

Funciona en Windows, Linux y macOS (este último sin probar). Pasos por sistema: **[docs/EJECUTAR.md](docs/EJECUTAR.md)**.
CMake usa las bibliotecas instaladas y descarga las que falten.

---

## 3. Fundamentos Matemáticos Clave

### A. Algoritmo de Selección 3D en Dos Fases (Ray Casting)
1. **Espacio NDC:** A partir de $(x_{\text{win}}, y_{\text{win}})$ de la ventana del SO:
   $$x_{\text{ndc}} = \frac{2 \cdot x_{\text{win}}}{W} - 1, \quad y_{\text{ndc}} = 1 - \frac{2 \cdot y_{\text{win}}}{H}$$
2. **Desproyección Inversa:** Utilizando $M_{\text{inv}} = (P \cdot V)^{-1}$:
   $$\vec{d}_{\text{mundo}} = \text{normalize}(p_{\text{lejano}} - p_{\text{cercano}}), \quad \vec{o}_{\text{mundo}} = p_{\text{cercano}}$$
3. **Broad-Phase:** Prueba de intersección Ray-AABB mediante el método de losas (*Slab Method* de Kay-Kajiya).
4. **Narrow-Phase:** Evaluación analítica triángulo por triángulo mediante el algoritmo de Möller-Trumbore, calculando distancias exactas $t > 0$ y coordenadas baricéntricas $(u, v)$ sobre la malla poligonal real.

### B. Atenuación Física Calibrada para 25 Metros
Para luces puntuales en interiores, se emplea la fórmula física de decaimiento cuadrático:
$$I_{\text{att}}(d) = \frac{1}{k_c + k_l \cdot d + k_q \cdot d^2}$$

Con $k_c = 1.0$, $k_l = 0.18$ y $k_q = 0.128$, a $d = 25\text{ m}$ la intensidad residual cae al 1%:
$$\text{Denominador} = 1.0 + 0.18(25) + 0.128(625) = 1.0 + 4.5 + 80.0 = 85.5 \implies I_{\text{att}}(25) = \frac{1}{85.5} \approx 1.17\%$$

Para prevenir fugas a través de muros hacia salas vecinas sin provocar un corte artificial abrupto, se aplica una función ventana cuártica suave de cuarto orden:
$$W(d, r) = \left[\text{clamp}\left(1 - \left(\frac{d}{r}\right)^4, 0, 1\right)\right]^2$$

### C. Proyección Planar por Eje Dominante
Para mallas sin mapa UV predefinido, se determinan las coordenadas $(u, v)$ proyectando los vértices sobre el plano ortogonal a la componente de mayor magnitud de su vector normal:
- Si $|N_y| \ge |N_x|$ y $|N_y| \ge |N_z|$ (Pisos / Techos) $\implies (u, v) = (x, z)$
- Si $|N_x| \ge |N_y|$ y $|N_x| \ge |N_z|$ (Paredes Este/Oeste) $\implies (u, v) = (z, y)$
- Si $|N_z| \ge |N_x|$ y $|N_z| \ge |N_y|$ (Paredes Norte/Sur) $\implies (u, v) = (x, y)$

---

## 4. Compilación y ejecución

```bash
git submodule update --init --recursive     # whisper.cpp
tools/descargar_modelos.sh                  # modelos de Whisper (no versionados)
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j$(nproc)
./build/grafiK
```

Pruebas (los `assert` se ejecutan también en Release):
```bash
(cd build && ctest)            # 15 pruebas: picking, BVH, pipeline, NavMesh, escenarios, voz, visemas...
./build/run_experiments 5 60   # 3 escenarios × 5 semillas -> results/experimentos/resumen.csv
./build/voice_eval             # audio -> Whisper -> comandos, por hablante y nivel de ruido
./build/grafiK --capture results/capturas   # recorrido automático con capturas
```

La IA de la consola de voz usa `ANTHROPIC_API_KEY` del entorno; sin clave funciona el intérprete
local. Detalles en `docs/VOZ.md`; estado y hallazgos en `docs/AUDITORIA.md`.

---

## 5. Controles

| Tecla / entrada | Acción |
|---|---|
| **Z** (mantener) | Hablar (pulsar para hablar). La consola de voz también admite manos libres y texto. |
| **R** | Repetir la última respuesta hablada. |
| **Shift + R** | Restablecer transformaciones y cámara. |
| **5–9** / **X** | Seguir a un integrante / pasar al siguiente. |
| **C** | Con un integrante seguido: alternar control manual (WASD) y automático (simulador). |
| **W A S D**, Shift, Ctrl, Espacio | Mover (correr, agacharse, saltar) al integrante manual o a la cámara. |
| **Q** | Sentarse / levantarse (integrante manual, asiento a menos de 2 m). |
| **E** | Abrir/cerrar la puerta que se mira (las bloqueadas por orden no se abren). |
| **1, 2, 3** / **4** | Entrar al hall del piso 1, 2 o 3 en primera persona / vista exterior. |
| **F** | Disparar la alarma del escenario cargado. |
| **Ctrl + Espacio** | Pausar / reanudar la simulación. |
| **B** / **L** | Apagón (solo luminarias de red) / linterna. |
| **T** / **G** / **N** | Ocultar techo / rutas y malla / multitud. |
| **M** | Phong ↔ Blinn-Phong. |
| **Clic izquierdo** | Picking: entidad, malla, triángulo, baricéntricas y normal (Inspector, sección 5). |
| **Arrastre izq.**, **clic der.**, **clic central**, rueda | Orbitar, mirar, desplazar, acercar. |
| **J/K**, **U/I**, **RePág/AvPág**, **P** | Rotar, cabecear, escalar y autorrotar la entidad seleccionada. |
| **TAB** | Capturar / liberar el ratón. |
| **V** | Colisión con muros ↔ modo espectador. |
| **F1** / **F2** / **F3** / **F4** | Ayuda / Inspector (incluye cajas AABB) / consola de voz / panel del docente. |
| **Esc** | Cancelar la voz en curso; si no hay, la colocación, la ayuda o el ratón capturado. |
| **F12** | Captura de pantalla. |
| **F4** → **Prueba final** | «Incendio aquí», «Sismo aquí», «Obstáculo», «Mover obstáculo» y luego clic sobre el piso: emergencia en un lugar no anunciado y obstáculos modificables. Todos replanifican al instante. |

Órdenes compuestas que el sistema descompone y ejecuta (sección 9.4 del enunciado y prueba final; ver
`tests/test_compound_commands.cpp`), por ejemplo: «Simula un incendio cerca de la escalera y dime cuántos
agentes no pueden evacuar», o «Se ha producido un incendio en el acceso principal. Identifica a las personas en
mayor riesgo, calcula rutas alternativas y explícame tu decisión». Los guiones de grabación de voz por integrante
están en `docs/GUIONES_VOZ.md`.

---

## 6. Módulos Avanzados Implementados

### A. Fase 4b: Avatares Placeholder 3D y Visemas Faciales
* Generación procedural en Blender headless (`tools/blender/make_placeholder_avatars.py`) de 5 avatares diferenciados para los integrantes (altura, complexión, ropa, piel neutra).
* Esqueleto anatómico estándar de 22 huesos con inclusión obligatoria del hueso mandibular `Jaw`.
* 4 clips de animación esquelética canónicos: `idle`, `walk`, `turn`, `react`.
* 8 Morph Targets (Shape Keys) faciales exportados en GLB: `viseme_rest`, `viseme_A`, `viseme_E`, `viseme_I`, `viseme_O`, `viseme_U`, `viseme_MBP`, `viseme_FV`.
* Carga genérica en C++ con Assimp (`assets/avatars/placeholder/<nombre>_PLACEHOLDER.glb`), priorizando `<nombre>_real.glb` si existe.
* Etiqueta tridimensional en viewport sobre la cabeza: `[PLACEHOLDER] <nombre>`.
* Compatibilidad con rigs externos hasta 100 huesos (como Mixamo) sin alteración de código.

### B. Fase 5: Simulación de Evacuación con Fuerzas Sociales
* Implementación en C++17 del Modelo de Fuerzas Sociales (Helbing & Molnár 1995; Helbing et al. 2000):
  * Fuerza hacia la velocidad deseada ($\tau = 0.5\text{ s}$).
  * Fuerza repulsiva socio-psicológica con anisotropía visual frontal ($w(\varphi)$, $\lambda = 0.5$).
  * Contacto elástico ($k = 1.2 \times 10^5\text{ kg/s}^2$) y fricción de deslizamiento ($\kappa = 2.4 \times 10^5\text{ kg/(m}\cdot\text{s)}$).
  * Repulsión de muros y barreras arquitectónicas.
* **Resolución Rígida Círculo-AABB (LearnOpenGL):** Garantiza matemáticamente 0 penetración o solapamiento de avatares contra muros del pabellón.
* **Población Configurable:** 5 integrantes del equipo + $N \in [15, 60]$ agentes de fondo (slider en Inspector).
* **Perfiles de Movilidad:** `NORMAL` ($v^0 \sim 1.3\text{ m/s}$) vs `REDUCED` ($v^0 \sim 0.65\text{ m/s}$, mayor radio corporal y retardo).
* **Puntaje Dinámico de Riesgo ($R_i \in [0, 100]$):** Calcula distancia restante a salida segura, densidad/congestión local, perfil de movilidad y estancamiento para identificar en tiempo real al Top 5 de agentes en mayor peligro y detectar cuellos de botella.
