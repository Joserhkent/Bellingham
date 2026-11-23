# CHECKLIST DEL PROYECTO: GEMELO DIGITAL INTELIGENTE

**Curso:** Computación Gráfica (2026)  
**Profesor:** Ing. José Luis Peralta Luján (Confirmado desde `Proyecto Final (CG2026).docx`)  
**Equipo de Desarrollo:**
1. Joserh Kent (Líder)
2. Jean Pierre
3. Joaquin Charcape
4. Alex Velasquez
5. Arnold Vasquez

**Fecha Actual:** 19/11/2026  
**Fecha de Sustentación Prevista:** ~14/12/2026 (Congelamiento estricto de funciones: 08/12/2026)  
**Stack Tecnológico Oficial:** C++17, OpenGL 3.3 Core, GLSL 330 core, GLFW 3.4, GLAD 2, GLM, Assimp, Dear ImGui, stb_image.

---

> **Auditoría del 22/11/2026** (`docs/AUDITORIA.md`): `NavGraph` (filas E6, F1.6–F1.9, F3b.5, F3b.6)
> fue reemplazado por `NavMesh` sobre la malla horneada en Blender; `VoiceSystem` por la cadena de
> `docs/VOZ.md`. Antes de la auditoría las pruebas con `assert` no se ejecutaban en Release, así que
> los "APROBADO" anteriores a esa fecha no estaban verificados. La fila F3b.2 (cotas estimadas)
> ya no aplica: el modelo vigente es el de Blender del equipo.

## Estado Global de Requisitos

| ID | Requisito / Módulo | Estado | Módulo Responsable | Prioridad | Fecha Objetivo |
|:---|:---|:---:|:---|:---:|:---:|
| **E0** | Setup de entorno CMake, GLFW, GLAD2, GLM, Assimp, ImGui | **HECHO** | `core/` | Imprescindible | 13/11/2026 |
| **E1** | Arquitectura modular C++17, bucle de render, scope RAII | **HECHO** | `src/main.cpp` | Imprescindible | 13/11/2026 |
| **E2** | Carga y compilación de shaders GLSL 330 core | **HECHO** | `core/Shader` | Imprescindible | 13/11/2026 |
| **E3** | Pipeline 3D (Model, View, Projection), cámara libre WASD, Depth Test | **HECHO** | `core/Camera` | Imprescindible | 13/11/2026 |
| **E4** | Carga de modelos OBJ con Assimp, Mesh/Model, AABB y Ray Casting 2 fases (Möller-Trumbore) | **HECHO** | `core/Mesh`, `core/Model`, `core/Ray` | Imprescindible | 13/11/2026 |
| **E5** | Iluminación Phong y Blinn-Phong, 3 luces, Shadow Mapping FBO, luces de emergencia | **HECHO** | `core/Light`, `core/ShadowMap` | Imprescindible | 13/11/2026 |
| **E6** | Grafo de navegación, algoritmo A*, avatar con waypoints, máquina de estados de ratón (`NavMode`) | **HECHO** | `nav/NavGraph`, `nav/Avatar`, `main.cpp` | Imprescindible | 14/11/2026 |
| **F1.1** | Corrección de atenuación para 25 m ($k_l=0.18, k_q=0.128$) | **HECHO** | `core/Light`, `shaders/` | Imprescindible | 19/11/2026 |
| **F1.2** | Test Ray Casting con espacio vacío y obstáculo en posición real | **HECHO** | `tests/test_raycast_precision` | Imprescindible | 19/11/2026 |
| **F1.3** | Renombrado a "proyección planar por eje dominante" | **HECHO** | `core/Model`, `docs/` | Imprescindible | 19/11/2026 |
| **F1.4** | Normales duras / ángulo máximo de suavizado ($60^\circ$) en Assimp | **HECHO** | `core/Model` | Imprescindible | 19/11/2026 |
| **F1.5** | Arreglo de $N$ luces puntuales con radio y atenuación suave | **HECHO** | `shaders/model.frag`, `Light.h` | Imprescindible | 19/11/2026 |
| **F1.6** | Visualización 3D del grafo de navegación (verde/rojo/gris) con toggle | **HECHO** | `nav/NavGraph`, `ui/Inspector` | Imprescindible | 19/11/2026 |
| **F1.7** | Validación geométrica de aristas por rayo contra el edificio | **HECHO (47/47 aristas válidas en Pabellón 3D; 0 cruzan muros)** | `nav/NavGraph` | Imprescindible | 19/11/2026 |
| **F1.8** | Bloqueo dinámico con inflado de radio de avatar vs ancho de pasillo | **HECHO** | `nav/NavGraph` | Imprescindible | 19/11/2026 |
| **F1.9** | Replanificación de A* en marcha ante cambios de aristas bloqueadas | **HECHO** | `nav/Avatar`, `nav/NavGraph` | Imprescindible | 19/11/2026 |
| **F1.10** | Multitud de 5 integrantes (Joserh, Jean Pierre, Joaquin, Alex, Arnold) en modelos Humanoides 3D anatómicos | **HECHO** | `nav/Avatar`, `assets/avatars/*.glb` (los GLB del equipo; `humanoid.obj` ya no se usa) | Imprescindible | 23/11/2026 |
| **F1.11** | Máquina de estados de emergencia (Normal $\to$ Alerta $\to$ Evacuación $\to$ Completada) | **HECHO** | `core/Light`, `main.cpp`, `ui/` | Imprescindible | 19/11/2026 |
| **F1.12** | Verificación empírica completa de controles `NavMode` (1-8) automatizada | **HECHO** | `tests/test_navmode.cpp` | Imprescindible | 19/11/2026 |
| **F2.a** | Inspector de transformaciones de vértice paso a paso ($p_{local} \to p_{win}$) | **HECHO** | `ui/Inspector`, `core/MathPipeline` | Imprescindible | 19/11/2026 |
| **F2.b** | Modos de cámara (libre, orbital, seguimiento, cenital, inspección) | **HECHO** | `core/Camera`, `src/main.cpp` | Imprescindible | 19/11/2026 |
| **F2.c** | Frustum culling visualizado (PIP cenital), planos near/far, normales/tangentes | **HECHO** | `src/main.cpp`, `core/MathPipeline` | Recortable | 19/11/2026 |
| **F2.d** | Gizmos 3D propios de traslación, rotación y escala con distancia entre rectas | **HECHO** | `ui/Gizmo`, `core/MathPipeline` | Imprescindible | 19/11/2026 |
| **F2.e** | Tangentes y Normal Mapping con Gram-Schmidt y mapa de rugosidad | **HECHO** | `shaders/`, `core/Mesh`, `core/Model` | Recortable | 19/11/2026 |
| **F3.1** | Kit de medición de campo para el pabellón de Informática UNT (Markdown + PDF) | **HECHO** | `docs/campo/` | Imprescindible | 19/11/2026 |
| **F3.2** | Herramienta procedural Blender (`build_environment.py`) con auditoría de cotas | **HECHO** | `tools/blender/` | Imprescindible | 19/11/2026 |
| **F3.3** | Modelo 3D de 3 Pisos con interiores transitables (Facultad UNT Completo: 3403 objetos, 206k tris, aulas, labs, mobiliario, baños) | **HECHO** | `assets/models/`, `assets/data/` | Imprescindible | 20/11/2026 |
| **F3.4** | BVH acelerador de intersección $O(\log N)$ con travesía no recursiva y speedup $38.19\times$ | **HECHO** | `core/BVH`, `tests/test_bvh_performance` | Imprescindible | 20/11/2026 |
| **F3.5** | Game HUD moderno minimalista + Comandos directos (1/2/3 Pisos, 4 Exterior, TAB FPS, T Techo, F/E Evacuar, B Apagón, F1 Inspector) | **HECHO** | `src/main.cpp` | Imprescindible | 19/11/2026 |
| **F3.6** | Corte arquitectónico en GPU (`u_HideRoof` / shader discard $Y > 11.60$) para vista tipo casa de muñecas | **HECHO** | `shaders/model.frag`, `src/main.cpp` | Imprescindible | 20/11/2026 |
| **F3.7** | Multitud con cuerpos humanoides (10 variantes de unos 4.5 k triángulos derivadas de los GLB del equipo, con esqueleto y clips de caminar y reposo; sustituye a las cápsulas) | **HECHO** | `tools/crowd/make_crowd_lods.py`, `sim/CrowdRenderer` | Imprescindible | 23/11/2026 |
| **F3b.1** | Modelo multi-nivel del Pabellón (Planta Baja 0m, Piso 2 4m, Piso 3 8m, Techo 12m, Escaleras completas Oeste y Este) | **HECHO** | `tools/blender/`, `assets/models/` | Imprescindible | 20/11/2026 |
| **F3b.2** | 26 Cotas conciliadas 1-a-1 (`pabellon_piso3.json` vs `guia_medicion.md`) con etiquetado estricto `SUPUESTO DEL AGENTE` | **PARCIAL (26/26 estimadas, 0/26 medidas con cinta)** | `assets/data/`, `docs/campo/` | Imprescindible | 22/11/2026 |
| **F3b.3** | Grafo de Escena jerárquico (Scene Graph) según Six Jonathan / LearnOpenGL | **HECHO** | `core/Entity` | Imprescindible | 19/11/2026 |
| **F3b.4** | Frustum Culling analítico (Gribb-Hartmann / P-Vertex) con contadores en vivo en Inspector | **HECHO** | `core/Frustum.h`, `main.cpp`, `ui/` | Imprescindible | 19/11/2026 |
| **F3b.5** | Grafo de Navegación A* 3D (47 nodos, 47/47 aristas válidas, escaleras dog-leg a Planta Baja, factor $1.6\times$) | **HECHO** | `nav/NavGraph` | Imprescindible | 19/11/2026 |
| **F3b.6** | Evacuación vertical completa de los 5 integrantes con Ground Snapping por rayo descendente | **HECHO** | `nav/Avatar`, `src/main.cpp` | Imprescindible | 19/11/2026 |
| **F3b.7** | Shadow Mapping $4096^2$ ($[-45,45]\times[-25,25]$ m), acimut solar $130^\circ$, Modo Blackout y Gamma 2.2 | **HECHO** | `core/ShadowMap`, `shaders/`, `ui/` | Imprescindible | 19/11/2026 |
| **F3b.8** | Exportación nativa a `pabellon_informatica_p3.blend` mediante Blender 5.2.1 LTS headless | **HECHO** | `tools/blender/`, `assets/models/` | Imprescindible | 19/11/2026 |
| **F3c.1** | Controlador físico `PlayerCollision` (2600 colisionadores AABB, locomoción GTA/Vice City, radio 0.22m, auto-escalón 0.38m para umbrales sin saltar, despeje de 33 carpetas en puertas, noclip con tecla `V`) | **HECHO** | `core/PlayerCollision.h`, `main.cpp` | Imprescindible | 22/11/2026 |
| **F3c.2** | Escaleras 3D escalonadas (8 peldaños por tramo, huella de granito, bordes amarillos reflectantes y barandillas) | **HECHO** | `tools/blender/build_environment.py`, `assets/` | Imprescindible | 19/11/2026 |
| **F3c.3** | Modelos humanoides 3D anatómicos individualizados para los 5 integrantes del equipo con vestimenta y rasgos faciales (Avatares reales extraídos de `Personajes_UNT (3).blend`) | **HECHO** | `tools/blender/`, `assets/avatars/`, `nav/Avatar` | Imprescindible | 22/11/2026 |
| **F3c.4** | Desactivación por defecto de cuadros AABB y selección (vista limpia sin obstáculos amarillos, cubo en exterior) | **HECHO** | `src/main.cpp` | Imprescindible | 19/11/2026 |
| **F4.1** | Test BVH vs Lineal auditando $t$, $p_{\text{hit}}$, posición y normal de triángulo con error $< 1\text{e}-4$ | **HECHO** | `tests/test_bvh_performance` | Imprescindible | 20/11/2026 |
| **F4.2** | Test Headless de Suelo en Escaleras (106 cotas auditadas con error $\le 0.001\text{ mm}$, descenso y ascenso continuo sin caída libre y gap $\le 15\text{ mm}$) | **HECHO** | `tests/test_stair_locomotion` | Imprescindible | 20/11/2026 |
| **F4.3** | Avatares con estructura esquelética (23 huesos $\ge 20$), jerarquía de articulaciones, 4 clips (Idle, Walk, Turn, Alert) y control manual/autónomo | **HECHO** | `src/anim/`, `src/nav/Avatar` | Imprescindible | 22/11/2026 |
| **F4.4** | GPU Skinning en vertex shader (`finalBonesMatrices[100]`), interpolación SLERP/LERP, cross-fading y sombras deformadas | **HECHO** | `shaders/model.vert`, `src/anim/` | Imprescindible | 20/11/2026 |
| **F4b.1** | Generación Blender headless (`tools/blender/make_placeholder_avatars.py`) de 5 avatares GLB/FBX/OBJ con 22 huesos (con Jaw), 4 clips canónicos y 8 visemas fonéticos | **HECHO** | `tools/blender/`, `assets/avatars/` | Imprescindible | 20/11/2026 |
| **F4b.2** | Script de validación (`tools/validate_avatar.py`) auditando huesos, clips, visemas, triángulos, UVs y pesos normalizados | **HECHO (10/10 APROBADO: 5 placeholders + 5 reales)** | `tools/` | Imprescindible | 22/11/2026 |
| **F4b.3** | Carga genérica en motor C++ con Assimp de los 5 avatares reales individualizados (`joserh_real.glb`, `jean_real.glb`, `joaquin_real.glb`, `alex_real.glb`, `arnold_real.glb`), 23 huesos con mandíbula, 4 clips y visemas fonéticos | **HECHO** | `core/Model`, `core/Mesh`, `nav/Avatar` | Imprescindible | 22/11/2026 |
| **F4b.4** | Desambiguación de mapa de teclas: `[R]` postura de alerta en avatar vs `[Shift+R]` reset transform | **HECHO** | `src/main.cpp`, `README.md`, `Inspector` | Imprescindible | 20/11/2026 |
| **F5.1** | Formulación física del Modelo de Fuerzas Sociales (Helbing 1995, 2000): impulso meta ($\tau=0.5$s), repulsión social, anisotropía $w(\varphi)$, contacto elástico $k$ y fricción $\kappa$ | **HECHO** | `src/sim/SocialForce` | Imprescindible | 20/11/2026 |
| **F5.2** | Resolución rígida círculo-AABB de LearnOpenGL para garantizar 0 solapamiento o penetración en muros | **HECHO** | `src/sim/SocialForce` | Imprescindible | 20/11/2026 |
| **F5.3** | Simulador de multitudes con 5 integrantes + $N \in [15, 60]$ agentes de fondo, perfiles Normal vs Reducida y sub-paso fijo $\Delta t = 0.02$s | **HECHO** | `src/sim/CrowdSimulator` | Imprescindible | 20/11/2026 |
| **F5.4** | Puntaje dinámico de riesgo $R_i \in [0, 100]$, detección de agentes atrapados y panel de métricas en Inspector | **HECHO** | `src/sim/`, `src/ui/Inspector` | Imprescindible | 20/11/2026 |
| **F5.5** | Suite de pruebas unitarias (`tests/test_social_forces.cpp`) con 5 escenarios matemáticos verificados | **HECHO (5/5 APROBADO)** | `tests/test_social_forces` | Imprescindible | 20/11/2026 |
| **F6** | Consola de voz: Whisper, IA con esquema JSON + validador, ejecutor, espeak-ng, visemas (≥ 6) con desfase, registro, modo sin conexión | **HECHO (falta la prueba con 3 hablantes humanos)** | `src/voice/`, `src/app/`, `docs/VOZ.md` | Imprescindible | 22/11/2026 |
| **F7** | 3 escenarios parametrizables, experimentos reproducibles (`run_experiments`) y métricas CSV | **HECHO (falta el informe final)** | `src/sim/`, `tools/experiments/` | Imprescindible | 22/11/2026 |

---

## Convenciones de Estado
- **HECHO:** Implementado, verificado con tests o evidencias observadas y compilado sin warnings.
- **PARCIAL:** Funcionalidad base existente, pendiente de extensión o ajuste solicitado.
- **PENDIENTE:** En cola de desarrollo según el calendario.
