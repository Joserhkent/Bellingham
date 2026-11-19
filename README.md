# Gemelo Digital - Motor Gráfico 3D (OpenGL 3.3 Core)

Proyecto universitario para la asignatura de **Computación Gráfica** (Universidad Nacional de Trujillo, 2026).
- **Docente:** [Pendiente de confirmación]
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
│       ├── building.obj          # Edificio real: 3 ambientes conectados + 2 rutas + obstáculos (18 mallas)
│       └── obstacle.obj          # Modelo 3D de caja de emergencia / obstáculo dinámico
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
│   ├── basic.vert / .frag        # Shaders para geometrías básicas y cubos de calibración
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
│   │   ├── NavGraph.h / .cpp     # Grafo 3D, validación geométrica de aristas y A*
│   │   └── Avatar.h / .cpp       # 5 avatares en cápsula con waypoints y replanificación continua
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

En distribuciones basadas en Ubuntu/Debian:

```bash
sudo apt-get update
sudo apt-get install -y git cmake build-essential libglfw3-dev libglm-dev libassimp-dev libimgui-dev libstb-dev
```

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

## 4. Compilación y Ejecución en Un Solo Paso

```bash
./run.sh
```
*(O alternativamente: `make run`)*

Para ejecutar los tests unitarios automatizados:
```bash
./build/test_pipeline_math
./build/test_raycast
./build/test_navmode
```

Para generar la batería completa de capturas de pantalla reales:
```bash
./build/generate_screenshots
```

---

## 5. Controles de Usuario y Máquina de Estados (NavMode)

| Entrada / Tecla | Acción |
|---|---|
| **Clic Izquierdo (< 4 px)** | **Seleccionar objeto 3D** con Ray Casting analítico (halo dorado y datos en Inspector). |
| **Arrastre Izquierdo (> 4 px)** | **Orbitar** alrededor del centro de la escena o del objeto seleccionado sin disparar selección al soltar. |
| **Clic Derecho (Mantener)** | Modo **Look**: orientación de vista con ratón sin alterar la posición de la cámara. |
| **Clic Central (Mantener)** | Modo **Pan**: traslación transversal en el plano de vista de la cámara. |
| **TAB** | Conmutar entre modo normal y modo **FPS** (cursor capturado, mira al centro, clic izquierdo selecciona al centro). |
| **ESC** | Liberar cursor y volver al modo `Idle` sin cerrar la ventana. |
| **F** | Ciclar máquina de estados de emergencia: `Normal` $\to$ `Alerta` (estrobo $\le 2\text{ Hz}$) $\to$ `Evacuacion` $\to$ `Normal`. |
| **W, A, S, D** / **Flechas** | Desplazar la cámara (adelante, izquierda, atrás, derecha). |
| **Espacio** / **Shift** | Elevar / Descender cámara verticalmente. |
| **Ctrl (Mantener)** | Vuelo rápido (aumenta velocidad 2.5x). |
| **M** | Conmutar entre modelo Phong clásico y Blinn-Phong. |
| **P** | Iniciar o pausar el giro automático de la entidad seleccionada. |
| **R** | Restablecer transformaciones y vista de cámara inicial. |
