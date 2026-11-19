# BITÁCORA DE DESARROLLO E ITERACIONES DE IA

**Proyecto:** Gemelo Digital Inteligente para Simulación y Evacuación de Emergencia  
**Repositorio:** `/home/joserh-kent/Escritorio/proyectos/grafiK`  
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
