# Arquitectura del Sistema: Gemelo Digital Inteligente

**Proyecto:** Gemelo Digital Inteligente para Simulación y Evacuación de Emergencia  
**Institución:** Universidad Nacional de Trujillo - Escuela de Informática (2026)  
**Equipo:** Joserh Kent (Líder), Jean Pierre, Joaquin Charcape, Alex Velasquez, Arnold Vasquez  
**Stack Tecnológico:** C++17, OpenGL 3.3 Core Profile, GLSL 330 core, GLFW 3.4, GLAD 2, GLM 1.0, Assimp 5.2, Dear ImGui, stb_image, whisper.cpp, espeak-ng.

---

## 1. Diagrama general de módulos

```mermaid
flowchart TD
    Main["main.cpp: arranque y bucle (528 líneas)"]
    subgraph App ["src/app: aplicación"]
        State["AppState: estado compartido con los callbacks"]
        Input["InputController: teclado, ratón, picking, WASD"]
        Team["TeamControl: integrantes, asientos, prueba del docente"]
        HUD["GameHUD: F1-F4, subtítulos, etiquetas"]
        Passes["SceneRenderer: sombras, cenital, uniformes"]
        Exec["CommandExecutor: ejecuta órdenes en el motor"]
        Auto["CaptureTour / VoiceBench: capturas y medición"]
    end
    subgraph Voice ["src/voice: voz"]
        Cap["AudioCapture + VAD"] --> STT["SpeechToText (Whisper)"]
        STT --> Interp["LLM / reglas"] --> Val["CommandValidator"]
        Val --> Target["CommandTarget (interfaz)"]
        TTS["TextToSpeech (espeak-ng)"] --> Vis["Visemes"]
    end
    subgraph Sim ["src/sim y src/nav: simulación"]
        Crowd["CrowdSimulator: fuerzas sociales, 50 Hz"] --> Nav["NavMesh: A* sobre 34 202 celdas"]
        Avatar["Avatar: integrantes"]
    end
    subgraph Core ["src/core y src/anim: motor gráfico"]
        Entity["Entity / Transform: grafo de escena"] --> Model["Model / Mesh / BVH"]
        Shader["Shader, ShadowMap, TextureGenerator"]
        Face["FaceVisemes, Animation, HumanoidRig"]
    end
    UI["src/ui: Inspector, VoicePanel, Gizmo"]

    Main --> App
    App --> Voice
    App --> Sim
    App --> UI
    Exec -. implementa .-> Target
    Exec --> Crowd
    Vis --> Avatar
    Sim --> Core
    UI --> Core
    Avatar --> Face
```

La dependencia `voice -> app` se eliminó con la interfaz `CommandTarget`. `core` y `anim` siguen dependiendo
entre sí (`Model` contiene huesos y clips; `FaceVisemes` usa `Model`): forman en la práctica un solo módulo.
Los callbacks de GLFW no reciben objeto, por eso el estado compartido sigue siendo global, reunido en `AppState.h`.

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
1. **Pase 1 (sombras):** mapa de profundidad de 2048 x 2048 con proyección ortográfica de 110 x 60 m. El edificio se guarda en una capa estática que solo se repite si cambia la luz, una entidad o una puerta; los personajes se añaden cada fotograma.
2. **Pase 2 (Escena Principal):** Renderizado completo de mallas, avatares y sombras con iluminación híbrida Phong / Blinn-Phong, mapeo de normales TBN, modulación por mapa de rugosidad, simulación de modo Blackout y corrección gamma 2.2.
3. **Pase 3 (vista cenital):** planta ortográfica con el frustum de la cámara principal, en un framebuffer propio a 10 Hz.
4. **Pase 4 (interfaz):** HUD de juego y, a demanda, ayuda (F1), inspector (F2), consola de voz (F3) y panel docente (F4).

### 2.4. Motor de Navegación 3D y Evacuación Multi-Nivel
- **Red:** 34 202 celdas de 0,25 m y 61 049 aristas exportadas de Blender (`navigation_graph.json`), 3 pisos, 30 ambientes y 5 salidas.
- **Algoritmo A\*:** Función de costo $f(n) = g(n) + h(n)$ con distancia euclidiana tridimensional como heurística admisible y penalización configurable de descenso de escaleras ($\text{stairCostFactor} = 1.6$).
- **Ground Snapping Vertical:** Cada avatar dispara un rayo vertical hacia abajo en cada cuadro contra la malla del edificio mediante BVH para ajustar su altura con suavizado exponencial sobre descansos, losas y peldaños.

### 2.5. Simulación de multitudes
`CrowdSimulator` avanza con paso fijo de 20 ms (independiente del render, con interpolación) mediante el modelo de
fuerzas sociales de Helbing. Humo, bloqueos y congestión modifican los costos de A* y provocan replanificación.

### 2.6. Voz
Captura con detección de voz, Whisper en un hilo de baja prioridad (4 hilos como máximo), interpretación por LLM o
reglas, dos barreras de validación y síntesis. Toda orden se ejecuta en el hilo principal.

### 2.7. Animación facial
Las shape keys de los GLB movían media cabeza en bloque (hasta 43 mm). `FaceVisemes` las sustituye al cargar, sin tocar
los archivos, por un campo suave con mandíbula y labios separados. Los deltas se suben una sola vez a un texture
buffer y `model.vert` / `shadow_depth.vert` los suman según los pesos; antes se resubía la malla cada fotograma.
Verificación: `test_placeholder_loading` (prueba 6) y `viseme_sheet`. Medición de rendimiento: `GRAFIK_NO_VSYNC=1 ./build/grafiK --bench-voz salida.csv`.
