# Arquitectura del Sistema: Gemelo Digital Inteligente

**Proyecto:** Gemelo Digital Inteligente para Simulación y Evacuación de Emergencia  
**Institución:** Universidad Nacional de Trujillo - Escuela de Informática (2026)  
**Equipo:** Joserh Kent (Líder), Jean Pierre, Joaquin Charcape, Alex Velasquez, Arnold Vasquez  
**Stack Tecnológico:** C++17, OpenGL 3.3 Core Profile, GLSL 330 core, GLFW 3.4, GLAD 2, GLM 1.0, Assimp 5.2, Dear ImGui, stb_image.

---

## 1. Diagrama General de Capas y Módulos

```mermaid
flowchart TD
    subgraph UI_Interaction ["Capa de Interfaz e Interacción"]
        Inspector["Inspector ImGui (Inspector.cpp)"]
        Gizmo3D["Gizmos 3D Propios (Gizmo.cpp)"]
        Callbacks["Gestor de Entrada GLFW (main.cpp)"]
    end

    subgraph Nav_Sim ["Capa de Navegación y Evacuación"]
        NavGraph["Grafo de Navegación A* 3D (NavGraph.cpp)"]
        Avatars["Multitud de Avatares (Avatar.cpp)"]
        GroundSnap["Ground Snapping por Rayo Descendente"]
    end

    subgraph Scene_Graph ["Grafo de Escena y Entidades"]
        Entity["Entidad Jerárquica (Entity.cpp)"]
        Transform["Transformaciones Locales (Transform.cpp)"]
        AABB["Cajas Delimitadoras (AABB.h)"]
        BVH["Árbol Espacial BVH (BVH.cpp)"]
    end

    subgraph Rendering_Pipeline ["Pipeline Gráfico y Shaders"]
        FrustumCull["Frustum Culling Gribb-Hartmann (Frustum.h)"]
        Shadows["Shadow Mapping PCF 4096² (ShadowMap.cpp)"]
        ModelShader["Shader Principal (model.vert / model.frag)"]
        LineShader["Shader de Líneas y Gizmos (line.vert / line.frag)"]
        ShadowShader["Shader de Profundidad (shadow_depth.vert / frag)"]
    end

    subgraph Geometry_Assets ["Recursos y Geometría"]
        ModelAssimp["Cargador de Modelos (Model.cpp / Mesh.cpp)"]
        ProceduralTex["Generador de Texturas (TextureGenerator.cpp)"]
        PabellonOBJ["Geometría Arquitectónica 3D (pabellon_informatica_p3.obj)"]
    end

    Callbacks --> Inspector
    Callbacks --> Gizmo3D
    Inspector --> Entity
    Inspector --> NavGraph
    Inspector --> Avatars
    Gizmo3D --> Entity

    NavGraph --> Avatars
    Avatars --> GroundSnap
    GroundSnap --> BVH

    Entity --> Transform
    Entity --> AABB
    Entity --> ModelAssimp
    ModelAssimp --> BVH
    ModelAssimp --> PabellonOBJ

    FrustumCull --> Entity
    FrustumCull --> ModelShader
    Shadows --> ShadowShader
    Shadows --> ModelShader
    ProceduralTex --> Entity
```

---

## 2. Descripción de Componentes Arquitectónicos

### 2.1. Grafo de Escena (Scene Graph Hierarchy)
- **Patrón:** Árbol jerárquico de nodos con punteros `parent` y lista de `children`.
- **Propagación de Transformaciones:**
  $$\mathbf{M}_{\text{world}} = \mathbf{M}_{\text{parent\_world}} \cdot \mathbf{M}_{\text{local}}$$
- **Evaluación Perezosa (Lazy Evaluation):** Cada nodo mantiene una bandera `m_isDirty`. Cuando se modifica la posición, rotación o escala, se activa `setDirty()` que se propaga a los descendientes. La matriz mundial solo se computa bajo demanda.
- **Caja Delimitadora Jerárquica:** El AABB en espacio de mundo se transforma mediante la matriz acumulada de mundo de la entidad:
  $$\text{AABB}_{\text{world}} = \text{localAABB}.\text{transform}(\mathbf{M}_{\text{world}})$$

### 2.2. Aceleración Espacial y Frustum Culling
1. **Frustum Culling (Gribb-Hartmann):**
   - Extrae los 6 planos del frustum ($\pi_{\text{left}}, \pi_{\text{right}}, \pi_{\text{bottom}}, \pi_{\text{top}}, \pi_{\text{near}}, \pi_{\text{far}}$) directamente a partir de la matriz combinada $M = P \cdot V$.
   - Descarta entidades invisibles probando el vértice extremo más favorable (P-vertex) de su AABB mundial contra cada plano antes de emitir llamadas de dibujo (`glDrawElements`).
   - Mantiene contadores en vivo (`CullStatistics`) de entidades procesadas en CPU, enviadas a GPU y descartadas.
2. **Árbol BVH (Bounding Volume Hierarchy):**
   - Árbol binario estricto construido en tiempo de inicialización sobre las mallas del edificio.
   - Partición espacial por mediana sobre el eje mayor (*Spatial Median Split*).
   - Acelera las consultas de selección por rayo (*Ray Casting*) y validación de aristas desde $O(N)$ lineal a $O(\log N)$ logarítmico, alcanzando aceleraciones observadas de más de $22\times$.

### 2.3. Pipeline de Renderizado Multi-Pase
El ciclo de renderizado por cuadro ejecuta cuatro pases secuenciales:
1. **Pase 1 (Sombra Dinámica):** Renderizado de las geometrías desde el punto de vista de la luz direccional hacia un Framebuffer de textura de profundidad de $4096 \times 4096$, utilizando una proyección ortográfica de $[-45, 45] \times [-25, 25]$ m.
2. **Pase 2 (Escena Principal):** Renderizado completo de mallas, avatares y sombras con iluminación híbrida Phong / Blinn-Phong, mapeo de normales TBN, modulación por mapa de rugosidad, simulación de modo Blackout y corrección gamma 2.2.
3. **Pase 3 (Viewport Secundario PIP):** Vista ortográfica cenital en esquina superior derecha que renderiza la planta del edificio y superpone en 3D los 8 vértices y aristas del frustum de la cámara principal.
4. **Pase 4 (Interfaz de Usuario HUD):** Renderizado de Dear ImGui con el Inspector del gemelo digital, advertencia de estado provisional, controles de cámaras, simulación de evacuación y auditoría de fuentes.

### 2.4. Motor de Navegación 3D y Evacuación Multi-Nivel
- **Red Tridimensional:** 37 nodos que cubren el Piso 3 ($y = 7.00$ m), las cajas de escaleras Este y Oeste con descansos en 4 tramos ($y = 5.25, 3.50, 1.75, 0.00$ m), y las salidas a la explanada exterior en Planta Baja ($y = 0.02$ m).
- **Algoritmo A\*:** Función de costo $f(n) = g(n) + h(n)$ con distancia euclidiana tridimensional como heurística admisible y penalización configurable de descenso de escaleras ($\text{stairCostFactor} = 1.6$).
- **Ground Snapping Vertical:** Cada avatar dispara un rayo vertical hacia abajo en cada cuadro contra la malla del edificio mediante BVH para ajustar su altura con suavizado exponencial sobre descansos, losas y peldaños.
