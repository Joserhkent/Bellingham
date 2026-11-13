# Gemelo Digital - Motor Gráfico 3D (OpenGL 3.3 Core)

Proyecto universitario para la asignatura de **Computación Gráfica**.
- **Desarrollador:** Joserh Kent
- **Docente:** José Luis Peralta Luján
- **Tecnologías:** C++17, OpenGL 3.3 Core, GLSL 330 core, GLFW, GLAD, GLM, Dear ImGui.

---

## 1. Arquitectura Modular

El proyecto implementa un motor gráfico propio y desacoplado, sin recurrir a motores comerciales:

```
grafiK/
├── CMakeLists.txt                # Configuración de compilación con C++17 y dependencias
├── .gitignore                    # Filtro de artefactos temporales y compilados
├── README.md                     # Documentación y guía de uso
├── external/
│   ├── glad/                     # Loader GLAD 2 para OpenGL 3.3 Core
│   └── imgui/                    # Backends GLFW y OpenGL3 para Dear ImGui
├── shaders/
│   ├── basic.vert                # Vertex shader (transformación MVP y paso de atributos)
│   └── basic.frag                # Fragment shader (color interpolado por cara)
└── src/
    ├── core/
    │   ├── Shader.h / .cpp       # Compilación, enlace y uniforms GLSL
    │   ├── Camera.h / .cpp       # Cámara libre 3D (Euler Yaw/Pitch, LookAt, Proyección)
    │   ├── Transform.h / .cpp    # Matriz Model (Traslación, Rotación, Escala)
    │   ├── CubeMesh.h / .cpp     # Malla 3D con VAO/VBO (36 vértices, 6 caras de colores)
    │   └── MathPipeline.h        # Demostración y cálculo matemático paso a paso
    ├── ui/
    │   └── Inspector.h / .cpp    # Interfaz de inspección gráfica (ImGui desacoplada)
    └── main.cpp                  # Inicialización, bucle principal y despacho de eventos
```

---

## 2. Demostración Matemática del Pipeline Gráfico

El motor calcula e inspecciona en tiempo real las transformaciones canónicas de cualquier vértice del cubo:

$$p_{\text{mundo}} = M \cdot p_{\text{local}}$$
$$p_{\text{vista}} = V \cdot p_{\text{mundo}}$$
$$p_{\text{clip}} = P \cdot p_{\text{vista}}$$
$$p_{\text{ndc}} = \frac{p_{\text{clip}}}{w_{\text{clip}}}$$
$$p_{\text{ventana}} = \begin{pmatrix} \frac{x_{\text{ndc}} + 1}{2} \cdot \text{ancho} + x_{\text{viewport}} \\ \frac{y_{\text{ndc}} + 1}{2} \cdot \text{alto} + y_{\text{viewport}} \\ \frac{z_{\text{ndc}} + 1}{2} \end{pmatrix}$$

---

## 3. Requisitos del Sistema

En distribuciones basadas en Debian/Ubuntu:

```bash
sudo apt-get update
sudo apt-get install -y git cmake build-essential libglfw3-dev libglm-dev libimgui-dev
```

---

## 4. Compilación y Ejecución

```bash
# 1. Crear carpeta de compilación
mkdir -p build && cd build

# 2. Generar Makefiles con CMake
cmake .. -DCMAKE_BUILD_TYPE=Release

# 3. Compilar
make -j$(nproc)

# 4. Ejecutar
./grafiK
```

---

## 5. Controles de Usuario

| Tecla / Acción | Función |
|---|---|
| **TAB** | Alterna entre modo **Cámara Libre** (mouse capturado) y modo **Inspector UI** (cursor libre). |
| **W / S** | Avanzar / Retroceder cámara. |
| **A / D** | Desplazamiento lateral (Strafe) izquierda / derecha. |
| **Espacio / Shift Izq.** | Elevar / Descender cámara en el eje Y del mundo. |
| **Movimiento del Mouse** | Orientación de la cámara (Yaw y Pitch con bloqueo en $\pm 89^\circ$). |
| **Rueda del Mouse (Scroll)** | Zoom / Modificación de campo de visión (FOV). |
| **ESC** | Salir de la aplicación limpiamente. |

---

## 6. Funcionalidades del Inspector Gráfico

- **Transformación del Modelo:** Ajuste interactivo de posición $(X, Y, Z)$, rotación en grados y escala no uniforme. Opción de auto-rotación continua.
- **Cámara y Proyección:** Visualización de posición y ángulos; alternancia entre proyección **Perspectiva** y **Ortográfica**.
- **Matrices del Pipeline:** Tablas detalladas de las matrices $4 \times 4$ ($M$, $V$, $P$ y $MVP$).
- **Trazabilidad de Vértices:** Selector de esquinas del cubo o vértice local arbitrario, con cálculo matemático explícito de coordenadas locales, de mundo, de vista, de clip, NDC y de ventana en píxeles.
