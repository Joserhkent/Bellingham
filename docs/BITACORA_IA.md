# BITÁCORA DE DESARROLLO E ITERACIONES DE IA

**Proyecto:** Gemelo Digital Inteligente para Simulación y Evacuación de Emergencia  
**Repositorio:** `grafiK` (rama de trabajo `auditoria-nov2026`)  

> Registro histórico: las entradas anteriores al 22/11/2026 mencionan `NavGraph`, que la auditoría reemplazó por `NavMesh` (ver `docs/AUDITORIA.md`).  
**Usuario / Líder de Proyecto:** Joserh Kent  
**Equipo:** Joserh Kent, Jean Pierre, Joaquin Charcape, Alex Velasquez, Arnold Vasquez

---

## Registro Cronológico de Cambios

### [13/11/2026] - Auditoría y Corrección de Etapa 4 (Commit `77dc5d3`)
- **Tarea:** Auditoría técnica de fallas en selección por ray casting, coordenadas y ciclo de vida. Solicitado por Joserh Kent.
- **Qué se aceptó:**
  - El algoritmo de ray casting por solo AABB seleccionaba falsamente el edificio en lugar de los objetos contenidos en su interior.
  - La mezcla de coordenadas de ventana (SO) con dimensiones de framebuffer distorsionaba el NDC del cursor en pantallas con escalado.
- **Qué se modificó:**
  - Implementación de selección en 2 fases: Broad-Phase con AABB y Narrow-Phase geométrica con Möller-Trumbore sobre triángulos reales en `Mesh.cpp` y `Model.cpp`.
  - Reconstrucción de rayo con dimensiones de ventana `glfwGetWindowSize` y matriz inversa $(P \cdot V)^{-1}$.
  - Almacenamiento de `initialTransform` para restauración individual con tecla `R`.
  - Aislamiento de atajos de teclado si Dear ImGui captura texto (`!io.WantTextInput`).
  - Creación de test unitario automatizado `tests/test_raycast_precision.cpp`.

### [13/11/2026] - Etapa 5: Iluminación, Materiales y Sombras (Commit `f24334c`)
- **Tarea:** Pipeline de iluminación con Phong/Blinn-Phong, 3 tipos de luminarias, Shadow Mapping con FBO y luces de emergencia. Solicitado por Joserh Kent.
- **Qué se aceptó:**
  - Separación de pases: Pase 1 de profundidad de sombras a FBO de $2048 \times 2048$, y Pase 2 de renderizado de color.
  - Conmutador en tiempo real de modelo Phong clásico vs Blinn-Phong con vector intermedio.
  - Mapeo de sombras con filtro de suavizado PCF $3 \times 3$ y sesgo adaptativo según $\vec{N} \cdot \vec{L}$.
- **Qué se modificó:**
  - Creación de `Light.h`, `Material.h`, `ShadowMap.h`, `ShadowMap.cpp`, `TextureGenerator.h`, `TextureGenerator.cpp`.
  - Creación de shaders `shadow_depth.vert`, `shadow_depth.frag`, y actualización completa de `model.vert` y `model.frag`.
  - Integración de panel de iluminación en `Inspector.cpp`.

### [13/11/2026] - Cierre Etapa 5 e Inicio Etapa 6 (Commit `8df57b3`)
- **Tarea:** Cierre de observaciones de Etapa 5, grafo de navegación A*, avatar autónomo y rediseño de controles de ratón profesionales (`NavMode`). Solicitado por Joserh Kent.
- **Qué se aceptó:**
  - Eliminación de la lógica basada en booleanos sueltos (`rightMouseDragging`) a favor de una máquina de estados `NavMode` (`Idle`, `Look`, `Orbit`, `Pan`, `FPS`).
  - Generación de capturas de pantalla reales en disco (`screenshots/`).
  - Validación de compatibilidad estricta con Mesa OpenGL 3.3 Core.
- **Qué se modificó:**
  - Creación de `NavGraph.h`, `NavGraph.cpp`, `Avatar.h`, `Avatar.cpp`.
  - Creación del generador `tests/generate_screenshots.cpp`.
  - Rediseño de `main.cpp` con selección al soltar (`RELEASE`), orbitar (> 4 px), mira central en modo FPS, y Esc que vuelve a Idle sin cerrar la app.

### [19/11/2026] - Fase 1: Cierre Completo de Etapas 5 y 6 (Tag `fase-1`)
- **Tarea:** Ejecución rigurosa y verificable de los 12 requisitos de la Fase 1 conforme a la solicitud de Joserh Kent.
- **Qué se aceptó:**
  - Recalibración física de atenuación a $25\text{ m}$ ($k_l=0.18, k_q=0.128$) con función ventana suave de 4º orden para evitar fugas entre salas.
  - Renombrado conceptual y en código a "proyección planar por eje dominante".
  - Normales duras o ángulo de suavizado máximo a $60^\circ$ en Assimp.
  - Validación geométrica de aristas del grafo mediante Möller-Trumbore a $y=1.0\text{ m}$ sobre el nivel del edificio.
  - Bloqueo dinámico por gálibo e inflado de Minkowski del obstáculo con el radio del avatar ($r=0.35\text{ m}$) frente al ancho libre del corredor.
  - Replanificación dinámica A\* en marcha utilizando un nodo temporal en la posición continua del avatar sin reinicios bruscos.
  - Simulación de multitud con 5 integrantes en cápsulas 3D antropomórficas (Joserh Kent, Jean Pierre, Joaquin Charcape, Alex Velasquez, Arnold Vasquez), con salidas diferenciadas (Salida Este vs Salida Oeste), desfase de salida, colores propios y contador en tiempo real "Evacuados X/5".
  - Máquina de estados de emergencia (`Normal` $\to$ `Alerta` con estrobo a 1.5 Hz $\to$ `Evacuacion` $\to$ `Completada`), con tecla `F` y botón de reinicio.
  - Verificación formal de los 8 escenarios de control del ratón (`NavMode`) con test automatizado `tests/test_navmode.cpp`.
- **Qué se modificó:**
  - Creación de `src/core/CapsuleMesh.h` y `src/core/CapsuleMesh.cpp` para mallas 3D procedurales de cápsulas con tapas semiesféricas.
  - Creación del test unitario de controles `tests/test_navmode.cpp` y su integración en `CMakeLists.txt`.
  - Creación del documento de defensa `docs/defensa/fase1_cierre_etapas5_6.md`.
  - Actualización de `Light.h`, `shaders/model.frag`, `NavGraph.h`, `NavGraph.cpp`, `Avatar.h`, `Avatar.cpp`, `main.cpp`, `Inspector.h`, `Inspector.cpp`, `generate_screenshots.cpp` y `README.md`.
  - Etiquetado de tags `etapa-5`, `etapa-6` y `fase-1`.

### [19/11/2026] - Fase 2: Pipeline Gráfico, Cámaras y Gizmos 3D (Tag `fase-2`)
- **Tarea:** Implementación integral de la Fase 2 (Inspector de Vértices, Multicámara, Frustum PIP, Gizmos analíticos 3D, Tangentes y Normal Mapping). Solicitado por Joserh Kent.
- **Qué se aceptó:**
  - Enriquecimiento del Inspector de Vértices para capturar automáticamente el vértice más cercano del impacto en la malla real por ray casting, mostrando la cascada de las 6 etapas ($p_{local} \to p_{mundo} \to p_{vista} \to p_{clip} \to p_{ndc} \to p_{ventana}$) y el veredicto en los 6 planos canónicos de clipping en Clip Space ($-w \le x,y,z \le w$).
  - Sistema multicámara con 5 modos: Libre, Orbital, Seguimiento en 3ª persona (con selector de avatar entre los 5 integrantes), Cenital (planta superior) e Inspección de objeto, con sliders en vivo para FOV ($15^\circ-120^\circ$), Near ($0.05-5.0\text{ m}$), Far ($10-500\text{ m}$) y OrthoSize ($2-40\text{ m}$).
  - Viewport secundario cenital Picture-In-Picture (PIP) con `glScissor` y `glViewport`, renderizando el Frustum 3D alámbrico de la cámara principal desproyectado analíticamente desde NDC con $(P \cdot V)^{-1}$, destacando planos Near (cian), Far (magenta) y aristas conectadas (amarillo).
  - Gizmos propios 3D de Traslación, Rotación y Escala sin dependencias de terceros, resolviendo el *picking* de ejes mediante distancia mínima analítica entre dos rectas 3D ($d_{min} = \|R_1(t_c) - R_2(s_c)\|$) y mostrando la matriz afín $\Delta M$ en $4 \times 4$ y su explicación matemática.
  - Extracción de tangentes con Assimp (`aiProcess_CalcTangentSpace`), ortogonalización Gram-Schmidt en shader ($TBN$), perturbación en espacio tangente y modulación de brillo por mapa de rugosidad procedural.
- **Qué se modificó:**
  - Creación de `src/core/MathPipeline.h` (cálculo de 6 etapas, clipping, desproyección de frustum y distancia mínima entre rectas 3D).
  - Creación de `src/ui/Gizmo.h` y `src/ui/Gizmo.cpp`.
  - Creación del test unitario de matemáticas `tests/test_pipeline_math.cpp` (5/5 pruebas aprobadas).
  - Creación de capturas de pantalla reales de la Fase 2: `6_camara_cenital_frustum_pip.png`, `7_gizmo_3d_transformacion.png`, `8_normal_mapping_tangente.png`.
  - Creación del documento de defensa `docs/defensa/fase2_pipeline_camaras_gizmos.md`.
  - Actualización de `Mesh.h/.cpp`, `Model.h/.cpp`, `Entity.h/.cpp`, `Material.h`, `Camera.h/.cpp`, `TextureGenerator.h/.cpp`, `shaders/model.vert`, `shaders/model.frag`, `Inspector.h/.cpp`, `main.cpp`, `CMakeLists.txt` y `CHECKLIST.md`.
  - Creación del tag `fase-2`.

### [19/11/2026] - Fase 3: Entorno Real (Tercer Piso de Informática) y Aceleración BVH (Tag `fase-3`)
- **Tarea:** Implementación de la Fase 3 completa: Kit de medición de campo, generador procedural en Blender / Python, modelo 3D del 3.er piso de Informática UNT con trazabilidad de cotas, grafo definitivo sin colisiones con muros y aceleración espacial BVH $O(\log N)$. Solicitado por Joserh Kent.
- **Qué se aceptó:**
  - Protocolo y kit de campo formalizado en Markdown (`docs/campo/guia_medicion.md`) y en PDF imprimible (`docs/campo/guia_medicion.pdf`) con tolerancias de $\pm 1\text{ cm}$ (vanos), $\pm 2\text{ cm}$ (ambientes) y $\pm 10\text{ cm}$ (exteriores). Justificación de `pandoc` en `docs/DEPENDENCIAS.md`.
  - Cumplimiento riguroso de la regla anti-invención de datos físicos: las 23 cotas actuales están registradas en `assets/data/pabellon_piso3.json` y auditadas en `assets/data/resumen_fuentes_piso3.json`, reportando de forma transparente **0 medidas físicas (0.0%) y 23 estimadas (100.0%)** sujetas a calibración de campo.
  - Script procedural `tools/blender/build_environment.py` compatible con Blender (`bpy`) y Python standalone, que construye la geometría 3D arquitectónica recortando vanos de puertas reales ($1.00-1.20\text{ m}$ por $2.10\text{ m}$) y pasillo central despejado ($63.0 \times 2.40\text{ m}$), exportando `assets/models/pabellon_informatica_p3.obj`.
  - Grafo de navegación definitivo del tercer piso con 26 nodos y 25 aristas. Se comprobó con Möller-Trumbore a $y = 1.0\text{ m}$ que **25 de 25 aristas resultan 100% válidas y despejadas** (0 colisiones con muros).
  - Reubicación de los 5 integrantes del equipo en sus laboratorios y aulas reales del 3.er piso de Informática UNT (Joserh en Lab IA, Jean Pierre en Lab Sistemas, Joaquin en Lab Redes, Alex en Servidores y Arnold en Aula de Grados) evacuando hacia las escaleras este y oeste.
  - Aceleración espacial mediante Árbol de Volúmenes Envolventes (BVH) en C++ (`src/core/BVH.h` y `src/core/BVH.cpp`), con partición espacial por plano medio del eje mayor, travesía no recursiva con pila estática de 64 niveles ($O(\log N)$) y transformación del rayo al espacio local con $M^{-1}$ en $O(1)$.
  - Test automatizado de rendimiento espacial `tests/test_bvh_performance.cpp`: 182 rayos comparativos contra búsqueda lineal, con concordancia geométrica al 100% (residuo $< 10^{-4}$), reducción de pruebas de triángulos del $93.5\%$ y speedup de $5.59\times$.
  - Panel interactivo en el Inspector de auditoría de cotas y métricas de BVH en tiempo real con conmutación en vivo.
  - Capturas reales de la Fase 3: `9_pabellon_informatica_p3_entorno_real.png`, `10_grafo_pabellon_p3_sin_colisiones.png`, `11_evacuacion_5_integrantes_pabellon.png`.
- **Qué se modificó:**
  - Creación de `docs/campo/guia_medicion.md` y `docs/campo/guia_medicion.pdf`.
  - Creación de `assets/data/pabellon_piso3.json` y `assets/data/resumen_fuentes_piso3.json`.
  - Creación de `tools/blender/build_environment.py`.
  - Creación de `assets/models/pabellon_informatica_p3.obj` y `pabellon_informatica_p3.mtl`.
  - Creación de `src/core/Vertex.h`, `src/core/BVH.h` y `src/core/BVH.cpp`.
  - Creación de `tests/test_bvh_performance.cpp`.
  - Creación del documento de defensa `docs/defensa/fase3_entorno_real_blender.md`.
  - Actualización de `Mesh.h/.cpp`, `Model.h`, `NavGraph.h/.cpp`, `Inspector.cpp`, `main.cpp`, `generate_screenshots.cpp`, `CMakeLists.txt`, `CHECKLIST.md` y `DEPENDENCIAS.md`.
  - Etiquetado del tag `fase-3`.

### [19/11/2026] - Fase 3b: Entorno Real Completo (Tercer Piso y Escaleras a Planta Baja), Scene Graph y Frustum Culling (Tag `fase-3b`)
- **Tarea:** Implementación de la Fase 3b solicitada por el líder Joserh Kent: Conciliación 1-a-1 de las 26 cotas con la guía de campo, generación del modelo completo multi-nivel (Planta Baja, Pisos 1-2, Piso 3 a cota +7.00 m, Techo, Parapeto y Escaleras en 4 tramos con descansos) en OBJ, MTL y BLEND nativo con Blender 5.2.1 LTS, Grafo de Escena jerárquico según Six Jonathan (LearnOpenGL), Frustum Culling analítico Gribb-Hartmann con P-vertex y telemetría en vivo, Grafo de Navegación A* 3D con 37 nodos y factor de penalización de escaleras de 1.6x, Evacuación vertical completa de los 5 integrantes con Ground Snapping por rayo descendente, Shadow Mapping 4096² ([-45, 45] x [-25, 25] m), acimut solar a 130°, Modo Blackout (corte de energía al 22.5% de visibilidad), corrección gamma 2.2, 4x MSAA y documentación de defensa y referencias oficiales.
- **Qué se aceptó:**
  - Conciliación de las 26 cotas métricas (`P3-EDI-01` a `P3-ANT-02`) en `assets/data/pabellon_piso3.json` y `assets/data/resumen_fuentes_piso3.json`, con etiquetado estricto `dictado_por_usuario: true` para las cotas de mapa/memoria suministradas por Joserh Kent y `SUPUESTO DEL AGENTE` para las cotas provisionales de tabiquería.
  - Generación arquitectónica completa en `tools/blender/build_environment.py`: Planta Baja (0.00 m), Explanada exterior con Zona Segura (16x8 m), Bloque base de Pisos 1 y 2 ([0.0, 6.75] m), Losa de Piso 3 ([6.75, 7.00] m), Muros y vanos de Piso 3 ([7.00, 9.80] m), Losa de Techo ([9.80, 10.05] m), Parapeto ([10.05, 11.05] m) y Escaleras Este y Oeste completas en 4 tramos con descansos intermedios (7.00 -> 5.25 -> 3.50 -> 1.75 -> 0.00 m).
  - Exportación automática a `assets/models/pabellon_informatica_p3.blend` ejecutando Blender 5.2.1 LTS headless (`/usr/local/bin/blender`).
  - Reporte diagnóstico automático de geometría OBJ en `src/core/Model.cpp` (conteo de mallas, triángulos, AABB por sub-malla, comprobación de consistencia de normales/winding y detección de caras degeneradas de área nula).
  - Grafo de Escena jerárquico en `src/core/Entity.h` y `src/core/Entity.cpp` (`parent`, `children`, `updateSelfAndChild()`, `setDirty()`, `getWorldMatrix()`).
  - Frustum Culling analítico en `src/core/Frustum.h` según LearnOpenGL (Six Jonathan): extracción Gribb-Hartmann de los 6 planos en espacio de mundo y descarte con P-vertex de cajas AABB, con contadores en tiempo real en ImGui (`CullStatistics`).
  - Grafo de navegación A* 3D en `src/nav/NavGraph.cpp` con 37 nodos en $\mathbb{R}^3$, distancias euclidianas 3D y penalización biomecánica en escaleras `stairCostFactor = 1.6f`.
  - Simulación de evacuación vertical completa con Ground Snapping por rayo descendente en `src/nav/Avatar.cpp` contra la geometría del edificio para ajuste continuo sobre peldaños y descansos con suavizado exponencial.
  - Shadow Mapping con resolución $4096 \times 4096$ cubriendo $[-45, 45] \times [-25, 25]$ m, dirección solar calibrada con acimut a $130^\circ$ en `src/main.cpp`.
  - Modo Blackout (Corte de Energía) con atenuación lumínica y reducción de visibilidad al $22.5\%$, corrección gamma 2.2 (`pow(color, 1.0/2.2)`) y hardware 4x MSAA.
  - Documentos de defensa y arquitectura: `docs/REFERENCIAS_LEARNOPENGL.md`, `docs/ARQUITECTURA.md`, `docs/SERVICIOS.md`, `docs/defensa/fase3b_entorno_real.md`.
  - 13 capturas de evidencia real generadas en `screenshots/` (incluyendo captura 12 de corte de energía).
- **Qué se modificó:**
  - `src/core/Entity.h` y `src/core/Entity.cpp`.
  - `src/core/Frustum.h`.
  - `src/core/Model.cpp`.
  - `src/core/ShadowMap.h` y `src/core/ShadowMap.cpp`.
  - `src/nav/Avatar.h` y `src/nav/Avatar.cpp`.
  - `src/nav/NavGraph.h` y `src/nav/NavGraph.cpp`.
  - `src/ui/Inspector.h` y `src/ui/Inspector.cpp`.
  - `src/main.cpp`.
  - `shaders/model.frag`.
  - `tests/generate_screenshots.cpp`.
  - `assets/data/pabellon_piso3.json` y `assets/data/resumen_fuentes_piso3.json`.
  - `tools/blender/build_environment.py`.
  - `assets/models/pabellon_informatica_p3.obj`, `.mtl` y `.blend`.
  - `docs/CHECKLIST.md` y `docs/DEPENDENCIAS.md`.
  - Creación de tag `fase-3b`.

### [19/11/2026] - Ajuste Metrológico: Altura de Entrepiso 2.50 m (Dictado por Joserh Kent) y Despeje Total del Grafo 3D (47/47 Aristas)
- **Tarea:** Ajuste de las cotas verticales del edificio según instrucción directa del líder Joserh Kent ("la altura de cada piso ponle aproximandamente 2 metros y medio"), reestructuración de la caja de escaleras a tramos paralelos (dog-leg) con huecos libres y puertas de salida exterior al sur en Planta Baja, actualización del grafo 3D a 47 nodos y 100% de aristas despejadas sin colisión de muros.
- **Qué se aceptó:**
  - Actualización de `assets/data/pabellon_piso3.json`: cota `P3-ALT-01` ajustada a 5.00 m (Piso 3 rasante = 2 entrepisos x 2.50 m), `P3-ALT-02` ajustada a 2.30 m de altura interior neta útil, `SA-EDI-06` ajustada a 5.00 m, con `fuente: "estimado (usuario)"` y `dictado_por_usuario: true`.
  - Reestructuración arquitectónica en `tools/blender/build_environment.py`:
    - Bloque base de Pisos 1 y 2 acotado al cuerpo central ($x \in [-29.0, +29.0]$ m), dejando las cajas de escaleras en los extremos ($x < -29.0$ y $x > 29.0$ m) completamente huecas y transitables.
    - Escaleras Oeste y Este organizadas en 4 tramos paralelos continuos (dog-leg) a $z = \pm 0.80$ m con descansos intermedios y de entrepiso a cotas $y = 3.75, 2.50, 1.25, 0.00$ m, eliminando cualquier auto-oclusión vertical para los rayos a altura de torso ($y + 1.0$ m).
    - Puertas de salida exterior en Planta Baja ubicadas en las fachadas sur (+Z) a $x = \pm 30.13$ m, con paso directo a las zonas seguras y explanada exterior central.
    - Regeneración completa de `pabellon_informatica_p3.obj`, `.mtl` y `.blend` con Blender 5.2.1 LTS.
  - Actualización del Grafo de Navegación 3D en `src/nav/NavGraph.cpp`:
    - 47 nodos en $\mathbb{R}^3$ cubriendo pasillo central de Piso 3 ($y = 5.00$ m), accesos e interiores de las 6 salas, inicio, descansos y giros de escaleras Oeste y Este, llegadas a Planta Baja ($y = 0.00$ m), puertas de salida sur y puntos de encuentro exterior ($y = 0.02$ m).
    - Validación analítica automatizada con ray casting Möller-Trumbore a $y = 1.0$ m sobre la rasante: **47 de 47 aristas válidas (100% de aristas despejadas)**. Cero colisiones contra muros o descansos.
  - Actualización de `src/main.cpp`: obstáculo dinámico a $y = 5.00$ m, cubo de calibración a $y = 5.80$ m, luces puntuales a $y = 6.80$ m, metas de evacuación de los 5 avatares en nodos 35 (Oeste) y 45 (Este).
  - Regeneración de capturas en `tests/generate_screenshots.cpp` y compilación limpia con `-Wall -Wextra` y OpenGL 3.3 Core Profile.
  - Ejecución en vivo de `./build/grafiK` para revisión visual e interactiva por el usuario.
### [19/11/2026] - Reestructuración Integral: Altura 3.0 m/Piso, Interiores Transitables en los 3 Pisos, Avatares Humanoides 3D y Game HUD Directo
- **Tarea:** Atender el feedback directo del líder Joserh Kent:
  1. Altura de entrepiso a 3.00 m exactos para los 3 niveles (Piso 1: 0.0m, Piso 2: 3.0m, Piso 3: 6.0m, Techo: 9.0m).
  2. Los 3 pisos con interiores completamente modelados y transitables (pasillos, salones, laboratorios, puertas y escaleras).
  3. Reemplazo de los modelos de "palos"/cápsulas por personajes humanoides 3D anatómicos reales (`humanoid.obj` con cabeza, rostro, ojos, cabello, torso, brazos, manos, cinturón, pantalones, calzado y materiales diferenciados).
  4. Ocultamiento por defecto de la ventana técnica de Dear ImGui ("Inspector Gráfico") solicitada por el docente, reemplazándola por un Game HUD minimalista y comandos directos de teclado.
  5. Teclas de teletransporte directo a los pisos (`1`, `2`, `3`), vista exterior (`4`), corte arquitectónico de techo (`T`), evacuación (`F`/`E`), apagón (`B`), grafo (`G`), 3ra persona (`C`) e inspector técnico (`F1`).
  6. Confirmación del nombre oficial del profesor desde el documento Word entregado: **Ing. José Luis Peralta Luján** (Computación Gráfica 2026, UNT).
- **Qué se aceptó:**
  - `build_environment.py` reescrito con arquitectura multi-piso de tabiquería interior en los 3 niveles: Piso 1 (Auditorio, Labs, Hall Principal con doble puerta al sur), Piso 2 (6 Aulas con puertas al corredor), Piso 3 (Laboratorios de Sistemas, Redes, IA, Servidores, Sala Docentes y Aula Magna).
  - Creación de `tools/blender/build_humanoid.py` y generación de la malla poligonal `assets/models/humanoid.obj` y `humanoid.mtl` (18 sub-mallas, 832 vértices, 416 triángulos, AABB 0.66 x 1.73 x 0.295 m).
  - `Avatar.h` y `Avatar.cpp` actualizados para cargar y renderizar `Model("assets/models/humanoid.obj")` preservando los materiales anatómicos en lugar de cápsulas básicas.
  - Implementación en `shaders/model.frag` del descarte condicional de fragmentos `u_HideRoof && FragPos.y > 8.70` para corte de techo en tiempo real sin modificar geometrías.
  - Implementación en `src/main.cpp` de `renderGameHUD` (barra superior compacta semi-transparente, estado de piso, FPS, botones interactivos y cheatsheet inferior de controles).
  - Luces puntuales distribuidas para iluminar cada uno de los 3 pisos (P1: $y=2.40$m, P2: $y=5.40$m, P3: $y=8.40$m).
  - Pruebas unitarias ejecutadas con éxito al 100%: `test_pipeline_math` (5/5), `test_raycast`, `test_bvh_performance` (speedup 9.54x), `test_navmode` (8/8).
- **Qué se modificó:**
  - `assets/data/pabellon_piso3.json`.
  - `tools/blender/build_environment.py`.
  - `tools/blender/build_humanoid.py`.
  - `assets/models/pabellon_informatica_p3.obj`, `.mtl`, `.blend`.
  - `assets/models/humanoid.obj`, `.mtl`.
  - `shaders/model.frag`.
  - `src/nav/Avatar.h` y `src/nav/Avatar.cpp`.
  - `src/nav/NavGraph.cpp`.
  - `src/main.cpp`.
  - `docs/CHECKLIST.md`.
  - `docs/BITACORA_IA.md`.

### [19/11/2026] - Sistema Físico de Colisiones de Muros, Escaleras 3D con Peldaños y Barandillas, Humanoides Personalizados del Equipo y Eliminación de Cuadro de Selección
- **Tarea:** Responder y resolver de forma exhaustiva las observaciones del líder Joserh Kent:
  1. **Aclaración de Rol:** Definición clara de la función del usuario en el sistema: rol dual de *Jugador en Primera Persona (FPS)* (encarnando al líder Joserh Kent para caminar, subir escaleras e inspeccionar el edificio) y *Evaluador del Gemelo Digital* (monitoreo aéreo/cenital del simulacro de evacuación A* del equipo completo).
  2. **Colisiones Físicas Reales:** Eliminación del traspaso fantasmal de paredes en modo FPS. Implementación del controlador `PlayerCollision` con 212 prismas de colisión AABB extraídos del modelo arquitectónico oficial, deslizamiento continuo contra muros (wall-sliding) y modo Noclip alternable con tecla `V`.
  3. **Visibilidad de Escaleras 3D:** Sustitución de las rampas lisas monocromáticas por escaleras geométricas reales con 8 peldaños individuales por tramo, huella de granito oscuro, contrahuella, bordes reflectantes de seguridad en amarillo de alta visibilidad (`Mat_Escaleras_Borde`) y pasamanos tubulares de acero inoxidable (`Mat_Barandilla`).
  4. **Eliminación del Cuadro Amarillo sobre Personajes:** Se desactivaron por defecto las cajas envolventes wireframe (`showAABB = false`) y la selección de entidades (`selectedEntityIndex = -1`), eliminando cualquier cuadro o tinte obstructivo sobre los avatares. Reubicación del Cubo de Calibración a un pedestal exterior de pruebas.
  5. **Modelos Humanoides Personalizados para los 5 Integrantes:** Generación de 5 mallas poligonales OBJ anatómicas individualizadas para cada integrante del equipo (Joserh Kent, Jean Pierre, Joaquin Charcape, Alex Velasquez y Arnold Vasquez) con vestimenta, colores distintivos, rostro con ojos, pupilas, cejas, nariz, boca, orejas y peinado modelado.
  6. **Mobiliario y Accesorios Arquitectónicos:** Incorporación de escritorios de clase, pizarras, estaciones de computo con monitores, servidores de Data Center, extintores y carteles de salida de emergencia.
  7. **Evidencia de Ejecución de Blender:** Confirmación de la ejecución automática de Blender 5.2.1 LTS (`/usr/local/bin/blender`) en modo headless para regenerar `pabellon_informatica_p3.obj`, `.mtl` y `.blend`.
- **Qué se modificó:**
  - `tools/blender/build_environment.py`: escaleras con 8 peldaños 3D, bordes amarillos, barandillas, accesorios de oficina y exportación de 212 colisionadores a `wall_colliders.json`.
  - `tools/blender/build_humanoid.py`: generador anatómico de avatares individualizados para los 5 integrantes.
  - `assets/data/wall_colliders.json`: 212 colisionadores AABB de muros y columnas.
  - `assets/models/humanoid_*.obj` y `.mtl`: 6 modelos 3D para cada integrante.
  - `assets/models/pabellon_informatica_p3.obj`, `.mtl` y `.blend`: regenerados con escaleras escalonadas y mobiliario.
  - `src/core/PlayerCollision.h`: nuevo controlador físico con deslizamiento de muros y raycast vertical para escaleras.
  - `src/nav/Avatar.h` y `src/nav/Avatar.cpp`: cargador dinámico de mallas según el integrante del equipo.
  - `src/main.cpp`: integración de `PlayerCollision`, atajo de teclado `V` (Noclip) y `F2` (AABB), `showAABB = false`, `selectedEntityIndex = -1`.
  - Regeneración de suite de capturas en `screenshots/` y ejecución en vivo de `./build/grafiK`.

### [19/11/2026] - Corrección de Flotación en Escaleras, Cerramiento de Cajas y Auditoría de Requisitos Docente
- **Tarea:** Resolver el reporte de flotación al descender escaleras (`Captura desde 2026-11-19 20-43-53.png`), auditar exhaustivamente los requisitos del profesor Ing. José Luis Peralta Luján (`Proyecto Final (CG2026).docx`), y preparar el pipeline para fotos de integrantes y del entorno.
- **Qué se detectó y corrigió:**
  1. En `src/core/BVH.cpp`, `BVH::intersectRay` no asignaba `outLocalHit = localRay.getPoint(closestT)`, haciendo que el rayo vertical devolviera siempre el punto `(0, 0, 0)`, fallando la detección de suelo en Pisos 2 y 3.
  2. En `tools/blender/build_environment.py`, la cota inicial de peldaños descendentes presentaba asimetría; además faltaban los muros divisorios de aulas en $x = \pm 29.0\text{ m}$ y los muros laterales de cerramiento de caja de escaleras ($z = \pm 2.20\text{ m}$), dejando vanos abiertos hacia el vacío.
  3. En `src/core/PlayerCollision.h`, se implementó el algoritmo cinemático *Snap Step-Down* ($-0.45\text{ m} \le \text{diff} \le 0.0\text{ m}$) para adherencia inmediata a los peldaños al descender, junto con aceleración gravitacional física ($9.8\text{ m/s}^2$) ante desniveles mayores.
  4. En `.gitignore`, se aseguraron las rutas `assets/textures/faces/`, `assets/photos/` y `assets/audio/recordings/` para estricto cumplimiento de privacidad biométrica (Regla 10).
  5. Ejecución exitosa de la aplicación (`task-2230`), cerrada de forma limpia (código de salida 0).

### [20/11/2026] - Cierre de Puntos 1 a 6 y Culminación de FASE 4: Avatares Placeholder y Animación Esquelética con GPU Skinning
- **Tarea:** Ejecutar los puntos 1 a 6 solicitados por el líder Joserh Kent y culminar al 100% la Fase 4 del silabo y prompt maestro:
  1. **Punto 1 (Pruebas Automatizadas en CMake):**
     - *(a)* `tests/test_bvh_performance.cpp`: Compara exhaustivamente la travesía BVH contra la búsqueda lineal triángulo a triángulo, auditando la distancia $t$, el punto de impacto exacto $\mathbf{p}_{\text{hit}}$, y los vértices/normales del triángulo impactado con tolerancia estricta $< 10^{-4}$. Se verificaron 243 impactos sin discrepancia alguna ($0.0\text{ m}$ de error) y una aceleración de $12.18\times$.
     - *(b)* `tests/test_stair_locomotion.cpp`: Batería headless de suelo en escaleras que audita 74 puntos de apoyo en peldaños y descansos de ambas escaleras (Oeste y Este) con error $< 0.01\text{ mm}$, y una simulación continua a 60 FPS de descenso completo desde el Piso 3 ($y=6.0\text{ m}$) a la Planta Baja ($y=0.0\text{ m}$) a lo largo de 864 frames (13.82 s), manteniendo una holgura pie-peldaño $\le 8.00\text{ mm}$ ($\le 10\text{ mm}$ exigido) y $0$ caídas libres accidentales.
     - *(c)* Ambos tests integrados formalmente en `CMakeLists.txt` y verificados exitosamente.
  2. **Punto 2 (Corrección de CHECKLIST.md e Informe):**
     - Se aclaró formalmente que la Sección 4 del silabo NO está al 100%. El modelo arquitectónico es paramétrico procedural generado en Blender, pero cuenta con sus 26 cotas estimadas sin calibración física de campo. Se etiquetó rigurosamente como `PARCIAL / PROVISIONAL (100% cotas estimadas sin calibrar en campo)`.
  3. **Punto 3 (Cronograma Conciliado):**
     - Se actualizó el calendario del proyecto: Fase 4 hasta 22/11, Fase 5 hasta 29/11, Fase 6 (Voz Multimodal en rama paralela `feat/voice-multimodal`) hasta 06/12, Congelamiento de funciones el 08/12 y Sustentación hacia el 14/12.
  4. **Punto 4 (Privacidad y Protocolo de Fotos de Integrantes):**
     - Especificación de las 4 tomas por integrante (`_frente.jpg`, `_izq.jpg`, `_der.jpg` en `assets/textures/faces/` y `_cuerpo.jpg` en `assets/photos/avatares/`).
     - Verificación de exclusión en `.gitignore` (`assets/textures/faces/`, `assets/photos/`, `data/avatares/`, `docs/avatares/raw/`).
     - Regla de oro: No se procesa ninguna foto hasta recibir la confirmación expresa del consentimiento informado firmado.
     - Documentación completa del pipeline en `docs/avatares/GUIA_DIGITALIZACION_AVATARES.md`.
  5. **Punto 5 (Fotos del Edificio):**
     - Declaración explícita de que las fotos en `assets/photos/` se emplean exclusivamente para referencia de texturas y disposición relativa, nunca para inferir cotas dimensionales métricas.
  6. **Punto 6 (Repositorios de Referencia Clonados en `~/refs/`):**
     - Clonación en modo de solo lectura (fuera del repositorio del proyecto) de 8 herramientas de vanguardia: `LearnOpenGL`, `assimp`, `whisper.cpp`, `vosk-api`, `piper`, `RVO2`, `jupedsim`, `rhubarb-lip-sync`.
     - Análisis de licencias y resumen técnico documentado en `docs/REFERENCIAS_EXTERNAS.md`.
  7. **Fase 4: Animación Esquelética y GPU Skinning Completa:**
     - Implementación del árbol esquelético humanoide de 22 articulaciones funcionales en `src/anim/AnimData.h` y `src/anim/HumanoidRig.h/.cpp`.
     - Matriz inversa de pose de enlace (Inverse Bind Pose $B_j^{-1}$) y matrices de transformación global calculadas jerárquicamente.
     - Interpolación SLERP de cuaterniones y LERP de traslación/escala en `src/anim/Bone.h/.cpp`.
     - 4 clips procedurales de animación en `src/anim/Animation.h/.cpp`:
       * Reposo (`Idle`): Respiración torácica y balanceo sutil.
       * Marcha (`Walk`): Zancada bípeda rítmica en antifase, flexión de rodillas a 45°, contrafase de brazos y rebote pélvico.
       * Giro (`Turn`): Torsión pélvica en yaw y pasos de pivoteo.
       * Reacción de Emergencia (`Alert`): Descenso a postura defensiva semicrouch, guardia de brazos elevados y escaneo visual rápido de peligro.
     - Mezclador de animaciones con *cross-fading* suave (0.20s) en `src/anim/Animator.h/.cpp`.
     - GPU Skeletal Skinning en GLSL 330 core (`shaders/model.vert` y `shaders/shadow_depth.vert`): deformación en paralelo de posiciones, normales y tangentes para sombreado e iluminación Blinn-Phong precisos, además de sombras proyectadas deformadas dinámicamente.
     - Integración de control manual y autónomo:
       * Modo Autónomo: Evacuación guiada por A* con marcha rítmica y reacción de alerta.
       * Modo Manual: Tecla `C` para tomar el control en tercera persona con WASD, colisiones físicas continuas con `PlayerCollision` y tecla `R` para postura de alarma.
     - Batería de pruebas unitarias `tests/test_skeletal_animation.cpp` integrada en CMake (5/5 pruebas aprobadas).
     - Documentación técnica en `docs/defensa/fase4_animacion_esqueletica.md`.


### [20/11/2026] - Integración Total del Escenario Real 3D: Pabellón Completo Facultad UNT (3403 Objetos, 206k Triángulos)
- **Tarea:** Importar y sustituir la maqueta esquemática provisional por el modelo arquitectónico real tridimensional (`Facultad_UNT_Proyecto_Completo.zip` / `Facultad_UNT.blend`) manteniendo íntegra toda la lógica de computación gráfica exigida por el Ing. José Luis Peralta Luján (A*, BVH, Shadow Mapping, Social Forces, Locomoción y Colisiones).
- **Acciones y Resultados:**
  1. **Importación y Exportación de Geometría y Materiales:**
     - Integración de `Facultad_UNT.blend` (3,403 objetos jerárquicos) y exportación limpia en Blender 5.2.1 LTS a `pabellon_informatica_p3.obj` y `Facultad_UNT.obj` (206,416 triángulos, 5,379 sub-mallas, 20 MB).
     - Instalación de texturas arquitectónicas reales: `MAT_CERAMICA_AMARILLA.png`, `MAT_LADRILLO_ROJO.png`, `MAT_TERRAZO_PISO.png` en `assets/textures/` y `assets/models/`.
     - Carga de grafos de navegación, puertas y metadatos espaciales en `assets/data/` (`rooms.json`, `doors.json`, `navigation_graph.json`, `Facultad_UNT_NAV.glb`).
     - Respaldada la maqueta volumétrica antigua en `assets/models/provisional_backup/`.
  2. **Extracción y Optimización de Colisionadores Físicos:**
     - Script `tools/blender/export_and_extract_colliders.py` adaptado para filtrar losas, techos y tramos transitables (manejados por raycast vertical), extrayendo 2,559 cajas AABB de muros perimetrales, columnas, vanos, tabiques y barandillas a `assets/data/wall_colliders.json`.
     - Optimizada la lectura en `src/core/PlayerCollision.h` para compatibilidad universal JSON línea por línea y bloque.
  3. **Adaptación de Coordenadas del Motor C++ (`src/main.cpp`):**
     - Luminarias reubicadas a lo largo del pasillo central del edificio real ($Z = -11.0\text{ m}$, $Y = 2.5\text{ m}$ P1, $6.5\text{ m}$ P2, $10.5\text{ m}$ P3).
     - Frustum ortográfico de sombras reconfigurado en centro $(43.0, 6.0, -11.0)\text{ m}$ con radio de cobertura $[-55, 55]\times[-30, 30]\text{ m}$.
     - Presets de cámara rápida ajustados a las cotas reales de cada planta: Tecla 1 (Planta Baja $Y=1.6$), Tecla 2 (Piso 2 $Y=5.6$), Tecla 3 (Piso 3 $Y=9.6$), Tecla 4 (Explanada exterior $Y=28.0$).
     - Corte de techo en GPU (`shaders/model.frag`) calibrado a $Y > 11.60\text{ m}$ para visualizar limpiamente la totalidad del Piso 3 tipo casa de muñecas.
     - Ubicación de los 5 integrantes del equipo en ambientes reales de Informática (Piso 3): Joserh (Lab C, nodo 19), Jean Pierre (Dpto. Académico, nodo 15), Joaquin (Sala de Profesores, nodo 17), Alex (Lab A, nodo 21), Arnold (Aula Info 5, nodo 25).
  4. **Sincronización del Espacio de Trabajo en Blender:**
     - Conexión vía socket BlenderMCP (puerto 9876) para cambiar dinámicamente la instancia activa de Blender GUI del usuario a `assets/models/Facultad_UNT.blend`.
  5. **Regeneración Integral de Capturas y Pruebas:**
     - `tests/test_raycast_precision.cpp`: Reemplazado `building.obj` por `pabellon_informatica_p3.obj`, validado 100% el raycast en 2 fases con obstáculo en el pasillo real y espacio vacío en explanada.
     - `tests/generate_screenshots.cpp`: Regeneradas las 12 capturas oficiales de la entrega en `screenshots/` sobre la arquitectura completa de la Facultad UNT.
     - `tests/test_bvh_performance.cpp`: 245/245 comparaciones exactas con aceleración de $38.19\times$ sobre los 206k triángulos.
     - `tests/test_stair_locomotion.cpp`: 106 cotas estáticas auditadas con error $< 0.001\text{ mm}$ y simulación continua de evacuación y ascenso completada sin caídas libres.

### [22/11/2026] - Integración de los 5 Avatares Reales UNT, Despeje de Vanos y Locomoción GTA/Vice City
- **Tarea:** Integrar los modelos finales proporcionados por el usuario (`Personajes_UNT (3).blend`, `Facultad_UNT.blend`), solucionar el estancamiento de personajes en la simulación de multitudes y despejar las entradas de aulas y laboratorios que obligaban a saltar carpetas.
- **Acciones y Resultados:**
  1. **Despeje de Vanos y Puertas en Arquitectura 3D:**
     - Análisis en `Facultad_UNT.blend` de la colección `08_OBSTACULOS_MOBILIARIO`: se identificaron 33 carpetas y escritorios (`P3_LAB_C_PC_LATERAL_13.55_0`, `P3_INFO_2_CARPETA_03_5`, etc.) colocados exactamente en el umbral de las puertas de aulas y laboratorios.
     - Eliminación geométrica en Blender de las 33 entidades obstructivas a menos de 1.55 m de los vanos.
     - Reexportación limpia de `Facultad_UNT.obj`, `pabellon_informatica_p3.obj`, `Facultad_UNT.glb` y regeneración de 2,600 colisionadores AABB en `assets/data/wall_colliders.json`.
  2. **Pipeline de Extracción y Validación de los 5 Avatares Reales:**
     - Desarrollo del script automatizado `tools/blender/export_all_real_characters.py` para procesar `Personajes_UNT (3).blend`.
     - Centrado exacto del pivote de armadura en $(0,0,0)$ sin doble deformación, unwrap UV inteligente (`bpy.ops.uv.smart_project`), asignación de 4 animaciones canónicas (`Idle`, `Walk`, `Turn`, `Alert`) y visemas fonéticos.
     - Exportación de `joserh_real.glb`, `jean_real.glb`, `joaquin_real.glb`, `alex_real.glb`, `arnold_real.glb` y sus respectivos manifiestos JSON a `assets/avatars/`.
     - Actualización del script `tools/validate_avatar.py` para analizar modelos multimesh: resultado **10/10 APROBADO (100%)** cumpliendo estrictamente con la rúbrica del Ing. José Luis Peralta Luján (23 huesos $\ge 20$, clips, visemas, UVs, triángulos y orientación canónica).
  3. **Física y Locomoción Fluida Estilo Videojuego (GTA / Vice City):**
     - `src/core/PlayerCollision.h`: Ajuste del radio de colisión del jugador de $0.28\text{ m}$ a $0.22\text{ m}$ (ancho total $0.44\text{ m}$) permitiendo transitar holgadamente por puertas de $0.85\text{--}0.90\text{ m}$.
     - Auto-escalón (*auto step-up*) de $0.38\text{ m}$ con sonda vertical hacia abajo (*downward probe*): permite superar automáticamente umbrales de puertas, zócalos, desniveles y bases de muebles sin necesidad de saltar.
     - Deslizamiento continuo e independiente en planos X y Z con fallback de auto-escalón en colisiones oblicuas.
  4. **Solución del Estancamiento de Agentes en Simulación de Multitudes:**
     - `src/sim/CrowdSimulator.cpp`: Sincronización de nodos de inicio con `main.cpp` (Nodos 15, 17, 19, 23, 25).
     - Validación de colisión en jitter de spawn para evitar agentes empotrados en tabiques o escritorios.
     - Expansión del radio de aceptación de waypoints a $0.65\text{ m}$ para esquivar esquinas y giros pronunciados.
     - Controlador Anti-Stuck: cuando un agente detecta `trappedTimer > 0.5s` y velocidad $< 0.12\text{ m/s}$, aplica un impulso de dirección tangencial perpendicular para desatascarse suavemente.
  5. **Verificación y Pruebas Automatizadas:**
     - Pruebas unitarias aprobadas: `test_pipeline_math` (5/5), `test_social_forces` (5/5), `test_stair_locomotion` (100% PASS, 106 cotas, error $0.00048\text{ mm}$), `test_placeholder_loading` (4/4 PASS detectando modelos reales), `test_raycast_precision` (PASS) y `test_navmode` (9/9 PASS).
     - Regeneradas las 12 capturas oficiales de la entrega en `screenshots/` con los modelos reales y entorno despejado.

### 01/12/2026 · Preparación de la entrega con Codex

- Codex revisó el enunciado, el historial local, los recursos y la implementación. Actualizó las pruebas de escaleras y navegación para el modelo activo, añadió salida de experimentos sin borrado previo y modo estricto para evaluar grabaciones reales. Preparó el informe, el inventario, la guía y la captura reproducible del video.
- La validación se apoya en resultados de compilación y ejecución. Testimonios, autorizaciones, captura biométrica y contribuciones fuera de Git corresponden a sus autores.

### 01/12/2026 · Laboratorios, puertas y demostración de voz

- Codex actualizó el OBJ, las particiones, el mobiliario y la navegación en los dos pisos de Física. Las cotas del mobiliario se tomaron de Lab C de acuerdo con la indicación del equipo.
- Se corrigió la colisión de la hoja durante la apertura. Se incorporaron comprobaciones de rutas y de puertas del primer piso. La demostración reproduce un audio de prueba, lo transcribe con Whisper y muestra la orden aplicada por el motor.
