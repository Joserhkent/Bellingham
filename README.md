# Gemelo Digital - Motor Gráfico 3D (OpenGL 3.3 Core)

Proyecto universitario para la asignatura de **Computación Gráfica**.
- **Desarrollador Responsable:** Joserh Kent
- **Docente:** José Luis Peralta Luján
- **Tecnologías:** C++17, OpenGL 3.3 Core, GLSL 330 core, GLFW, GLAD, GLM, Assimp, Dear ImGui, stb_image.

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
│       ├── building.obj          # Edificio real: 3 ambientes conectados + 2 rutas + obstáculos (19 mallas)
│       └── obstacle.obj          # Modelo 3D de caja de emergencia / obstáculo dinámico
├── external/
│   ├── glad/                     # Loader GLAD 2 para OpenGL 3.3 Core (gl.h, gl.c)
│   └── imgui/                    # Backends GLFW y OpenGL3 para Dear ImGui
├── shaders/
│   ├── basic.vert / .frag        # Shaders para geometrías básicas y cubos de calibración
│   ├── model.vert / .frag        # Shaders para modelos complejos (iluminación, texturas, resalte de selección)
│   └── line.vert / .frag         # Shaders para cajas envolventes (AABB) y rayos de depuración
└── src/
    ├── core/
    │   ├── Shader.h / .cpp       # Compilación, enlace y uniforms GLSL con fallback de rutas
    │   ├── Camera.h / .cpp       # Cámara libre 3D (Euler Yaw/Pitch, LookAt, Proyecciones, reset)
    │   ├── Transform.h / .cpp    # Matriz Model (Traslación, Rotación, Escala)
    │   ├── CubeMesh.h / .cpp     # Malla 3D básica mediante VAO/VBO
    │   ├── Mesh.h / .cpp         # Malla poligonal GPU (VAO, VBO, EBO, texturas y cálculo de AABB local)
    │   ├── Model.h / .cpp        # Cargador de modelos 3D con Assimp (recorrido de nodos, materiales y texturas)
    │   ├── Entity.h / .cpp       # Objeto de escena (Transform, AABB de mundo, selección y dibujo)
    │   ├── AABB.h                # Caja delimitadora alineada con los ejes y algoritmo Slab de intersección
    │   ├── Ray.h                 # Estructura de rayo 3D y desproyección de pantalla a mundo (P^-1 * V^-1)
    │   ├── AABBRenderer.h / .cpp # Renderizador alámbrico de cajas delimitadoras en 3D
    │   ├── MathPipeline.h        # Demostración matemática paso a paso de las 6 etapas
    │   └── stb_image.cpp         # Implementación de carga de imágenes para texturas
    ├── ui/
    │   └── Inspector.h / .cpp    # Interfaz de inspección gráfica (ImGui desacoplada del render)
    └── main.cpp                  # Ciclo principal de renderizado, vsync, selección por Ray Casting y RAII
```

---

## 2. Requisitos y Dependencias del Sistema

En distribuciones basadas en Ubuntu/Debian:

```bash
sudo apt-get update
sudo apt-get install -y git cmake build-essential libglfw3-dev libglm-dev libassimp-dev libimgui-dev libstb-dev
```

### Licencias de Bibliotecas Integradas:
- **Assimp:** Licencia BSD de 3 cláusulas (Permisiva). Carga mallas en formatos OBJ, glTF, FBX, DAE, etc.
- **GLAD 2:** Licencia MIT / Dominio Público (Khronos Group). Carga punteros de función OpenGL 3.3 Core.
- **GLM:** Licencia MIT (The Happy Bunny License). Álgebra lineal y matemática de gráficos.
- **GLFW:** Licencia zlib/libpng. Gestión de ventanas, contextos OpenGL y eventos.
- **Dear ImGui:** Licencia MIT (Omar Cornut). Interfaz de depuración e inspección gráfica.
- **stb_image:** Licencia MIT / Dominio Público (Sean Barrett). Decodificación de texturas PNG/JPG.

---

## 3. Algoritmo de Selección 3D (Ray Casting)

El motor implementa la desproyección matemática completa desde la ventana del sistema operativo hasta el espacio tridimensional de la escena:

1. **Coordenadas de Ventana:** Se obtienen $(x_{\text{win}}, y_{\text{win}})$ desde el cursor del ratón.
2. **Espacio NDC:** Mapeo al rango canónico $[-1, 1]$:
   $$x_{\text{ndc}} = \frac{2 \cdot x_{\text{win}}}{W} - 1, \quad y_{\text{ndc}} = 1 - \frac{2 \cdot y_{\text{win}}}{H}$$
3. **Desproyección Inversa:** Utilizando la matriz inversa de la cámara:
   $$M_{\text{inv}} = (P \cdot V)^{-1} = V^{-1} \cdot P^{-1}$$
   $$p_{\text{cercano}} = M_{\text{inv}} \begin{pmatrix} x_{\text{ndc}} \\ y_{\text{ndc}} \\ -1 \\ 1 \end{pmatrix}, \quad p_{\text{lejano}} = M_{\text{inv}} \begin{pmatrix} x_{\text{ndc}} \\ y_{\text{ndc}} \\ 1 \\ 1 \end{pmatrix}$$
4. **Construcción del Rayo:**
   $$\vec{d}_{\text{mundo}} = \text{normalize}(p_{\text{lejano}} - p_{\text{cercano}}), \quad \vec{o}_{\text{mundo}} = p_{\text{cercano}}$$
5. **Prueba de Intersección Ray-AABB (Slab Method de Kay-Kajiya):**
   Para cada eje $i \in \{x, y, z\}$ se calculan los planos de entrada y salida:
   $$t_{0, i} = \frac{\text{min}_i - o_i}{d_i}, \quad t_{1, i} = \frac{\text{max}_i - o_i}{d_i}$$
   Si $\max(t_{\text{entrado}}) \le \min(t_{\text{salida}})$ y $t > 0$, existe intersección. Se selecciona el objeto con el menor $t_{\text{hit}} > 0$.

---

## 4. Compilación y Ejecución en Un Solo Paso

```bash
./run.sh
```
*(O alternativamente: `make run`)*

---

## 5. Controles de Usuario

| Entrada / Tecla | Acción |
|---|---|
| **Click Izquierdo** | **Seleccionar objeto 3D con Ray Casting** (clic directo sobre el edificio, obstáculo o cubo). |
| **Click Derecho (Mantener)** | Orientar la cámara con el ratón (estilo Blender / Unreal). Al soltar, el cursor queda libre. |
| **TAB** | Alternar modo de cámara libre continua (mouse bloqueado permanentemente). |
| **W, A, S, D** / **Flechas** | Desplazar la cámara (adelante, izquierda, atrás, derecha). |
| **Espacio** / **Shift** | Elevar / Descender cámara verticalmente. |
| **Ctrl (Mantener)** | Vuelo rápido (aumenta velocidad 2.5x). |
| **J / L** | Rotar el objeto seleccionado en el eje Y (horizontal). |
| **I / K** | Rotar el objeto seleccionado en el eje X (vertical). |
| **U / O** | Reducir / Aumentar la escala del objeto seleccionado. |
| **P** | Iniciar o pausar el giro automático del objeto seleccionado. |
| **R** | Restablecer transformaciones y vista de cámara inicial. |
| **ESC** | Salir de la aplicación limpiamente. |
