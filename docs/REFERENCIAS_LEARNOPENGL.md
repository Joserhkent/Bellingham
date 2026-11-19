# Tabla de Referencias y Atribución Oficial: LearnOpenGL

**Proyecto:** Gemelo Digital Inteligente para Simulación y Evacuación de Emergencia  
**Curso:** Computación Gráfica (Universidad Nacional de Trujillo, 2026)  
**Equipo de Desarrollo:**
- Joserh Kent (Líder / Autor de integración)
- Jean Pierre
- Joaquin Charcape
- Alex Velasquez
- Arnold Vasquez

---

## 1. Licencia de LearnOpenGL y Política de Atribución

El material teórico y de referencia base del curso proviene de **LearnOpenGL** (https://learnopengl.com), desarrollado por **Joey de Vries** y autores invitados de la comunidad gráfica.

Conforme a los términos de la licencia **Creative Commons Attribution-NonCommercial 4.0 International (CC BY-NC 4.0)** (https://creativecommons.org/licenses/by-nc/4.0/):
- **Uso no comercial académico:** Todo el código y conceptos adaptados son empleados exclusivamente con fines educativos y de investigación en la UNT.
- **Atribución de autoría:** Todos los archivos de código fuente adaptados incluyen en su encabezado el autor correspondiente, enlace al capítulo de LearnOpenGL y enlace a la licencia CC BY-NC 4.0.
- **Originalidad y autoría de shaders:** De acuerdo a las pautas de evaluación del curso, todos los shaders (`model.vert`, `model.frag`, `line.vert`, `line.frag`, `shadow_depth.vert`, `shadow_depth.frag`) han sido diseñados, adaptados y extendidos por el equipo estudiantil para soportar múltiples fuentes de luz en bucle, cálculo adaptativo de sesgo de sombras, mapeo de rugosidad perceptual PBR, modo de corte de energía (Blackout), iluminación estroboscópica de emergencia y corrección gamma analítica.

---

## 2. Matriz de Correspondencia: Código del Motor $\leftrightarrow$ Capítulo de LearnOpenGL

| Módulo / Clase | Archivos Fuente | Capítulo Oficial de LearnOpenGL | Autor Original | Qué se adaptó o cambió |
| :--- | :--- | :--- | :--- | :--- |
| **Cámara y Viewports** | `src/core/Camera.h`<br>`src/core/Camera.cpp` | [/Getting-started/Camera](https://learnopengl.com/Getting-started/Camera) | Joey de Vries | Se adaptó la convención de ángulos de Euler (Yaw/Pitch) y `glm::lookAt`. Se extendió a **5 modos de cámara**: `LIBRE` (WASD + mouse), `ORBITAL` (rotación esférica alrededor de pivote), `SEGUIMIENTO` (tercera persona fija tras avatar), `CENITAL` (proyección ortográfica) e `INSPECCIÓN` (foco local con zoom suave). |
| **Shaders y Pipeline** | `src/core/Shader.h`<br>`src/core/Shader.cpp` | [/Getting-started/Shaders](https://learnopengl.com/Getting-started/Shaders) | Joey de Vries | Clase RAII para compilación y enlace de shaders `#version 330 core`. Se añadieron utilitarios de volcado de matrices `glm::mat4`, vectores, arrays de estructuras uniformes y validación rigurosa de errores de enlace. |
| **Carga de Modelos y Mallas** | `src/core/Mesh.h`<br>`src/core/Mesh.cpp`<br>`src/core/Model.h`<br>`src/core/Model.cpp` | [/Model-Loading/Mesh](https://learnopengl.com/Model-Loading/Mesh)<br>[/Model-Loading/Model](https://learnopengl.com/Model-Loading/Model)<br>[/Model-Loading/Assimp](https://learnopengl.com/Model-Loading/Assimp) | Joey de Vries | Recorrido recursivo de nodos Assimp. Se añadió: reporte diagnóstico de geometría OBJ (conteo de caras degeneradas de área nula, comprobación de consistencia de winding/normales), preservación de aristas duras arquitectónicas mediante umbral de suavizado de 60° (`AI_CONFIG_PP_GSN_MAX_SMOOTHING_ANGLE`), generación de UVs de respaldo por proyección planar por eje dominante, y árbol BVH de triángulos integrado. |
| **Grafo de Escena (Scene Graph)** | `src/core/Entity.h`<br>`src/core/Entity.cpp` | [/Guest-Articles/2021/Scene/Scene-Graph](https://learnopengl.com/Guest-Articles/2021/Scene/Scene-Graph) | Six Jonathan | Jerarquía de nodos espaciales con punteros `parent` y `children`, matriz local (`transform.getModelMatrix()`) y matriz de mundo acumulada (`worldMatrix`). Se implementó propagación perezosa (lazy evaluation) con `setDirty()`, actualización recursiva `updateSelfAndChild()` y cálculo jerárquico de AABB mundial. |
| **Frustum Culling** | `src/core/Frustum.h` | [/Guest-Articles/2021/Scene/Frustum-Culling](https://learnopengl.com/Guest-Articles/2021/Scene/Frustum-Culling) | Six Jonathan | Extracción analítica de los 6 planos del Frustum a partir de la matriz combinada $M = P \cdot V$ mediante el método Gribb-Hartmann. Descarte de entidades fuera del campo de visión probando el vértice extremo más alejado (P-vertex) de la caja AABB contra cada plano. Se integraron estadísticas en tiempo real (`CullStatistics`) en el Inspector ImGui. |
| **Sombras Dinámicas (Shadow Mapping)** | `src/core/ShadowMap.h`<br>`src/core/ShadowMap.cpp`<br>`shaders/shadow_depth.*` | [/Advanced-Lighting/Shadows/Shadow-Mapping](https://learnopengl.com/Advanced-Lighting/Shadows/Shadow-Mapping) | Joey de Vries | Framebuffer con textura de profundidad (`GL_DEPTH_COMPONENT`). Se extendió la resolución a **$4096 \times 4096$**, proyección ortográfica rectangular amplia ($[-45, 45] \times [-25, 25]$ m) para cubrir el pabellón de 69.28 m y la explanada, sesgo adaptativo según pendiente de superficie ($bias = \max(u\_bias \cdot (1 - N \cdot L), 0.15 \cdot u\_bias)$) y filtro PCF 3x3 de suavizado de penumbra. |
| **Iluminación Phong & Blinn-Phong** | `shaders/model.frag`<br>`src/core/Light.h` | [/Lighting/Basic-Lighting](https://learnopengl.com/Lighting/Basic-Lighting)<br>[/Lighting/Multiple-lights](https://learnopengl.com/Lighting/Multiple-lights)<br>[/Advanced-Lighting/Advanced-Lighting](https://learnopengl.com/Advanced-Lighting/Advanced-Lighting) | Joey de Vries | Soporte simultáneo para luz direccional (Sol exterior con acimut alineado a 130°), array de luces puntuales interiores con radio y ventana suave de atenuación, y luz focal (Spotlight). Selección interactiva en tiempo real entre modelo clásico de Phong ($\vec{R} \cdot \vec{V}$) y modelo optimizado de Blinn-Phong ($\vec{N} \cdot \vec{H}$). |
| **Normal Mapping & Espacio Tangente** | `shaders/model.vert`<br>`shaders/model.frag`<br>`src/core/TextureGenerator.cpp` | [/Advanced-Lighting/Normal-Mapping](https://learnopengl.com/Advanced-Lighting/Normal-Mapping) | Joey de Vries | Cálculo del espacio tangente por vértice, matriz TBN ortogonalizada con Gram-Schmidt ($\vec{T}' = \text{normalize}(\vec{T} - (\vec{T} \cdot \vec{N})\vec{N})$), y transformación de normales muestreadas en espacio de mapa de normales al espacio de mundo. |
| **Corrección Gamma (Gamma 2.2)** | `shaders/model.frag`<br>`src/main.cpp` | [/Advanced-Lighting/Gamma-Correction](https://learnopengl.com/Advanced-Lighting/Gamma-Correction) | Joey de Vries | Transformación final de los cálculos lineales de color a espacio sRGB perceptualmente uniforme: $\vec{C}_{\text{gamma}} = \vec{C}_{\text{lineal}}^{1 / 2.2}$. Integración de toggle interactivo en el Inspector y hardware MSAA 4x (`GL_MULTISAMPLE`). |

---

## 3. Módulos Desarrollados Íntegramente por el Equipo (Sin Base en LearnOpenGL)

Los siguientes subsistemas fueron modelados, codificados y evaluados matemáticamente por el equipo de proyecto, al no estar contemplados en el temario estándar de LearnOpenGL:

1. **Aceleración Espacial BVH (Bounding Volume Hierarchy):**
   - Construcción de árbol binario de cajas delimitadoras con partición por mediana espacial sobre el eje mayor (*Spatial Median Split*).
   - Reducción del 95.5% de pruebas de intersección respecto a la búsqueda exhaustiva lineal $O(N)$.
   - Factor de aceleración medido: $> 22\times$.
2. **Selección Ray Casting en Dos Fases con Möller-Trumbore:**
   - Desproyección analítica de cursor de ventana a rayo 3D mundial.
   - Transformación del rayo al espacio local de cada entidad mediante $M^{-1}$.
   - Fase A (Broad Phase): AABB Acelerada. Fase B (Narrow Phase): Intersección geométrica exacta baricéntrica con triángulo.
3. **Gizmos Propios de Transformación 3D (Traslación y Escala):**
   - Geometría de ejes de coordenadas renderizados sin librerías externas de gizmos.
   - Algoritmo analítico de distancia mínima entre dos rectas alabeadas en $\mathbb{R}^3$ para arrastre exacto en espacio de mundo.
4. **Grafo de Navegación A\* Tridimensional y Evacuación Multi-Nivel:**
   - Red de 37 nodos y aristas en $\mathbb{R}^3$ que conectan los 6 ambientes del Piso 3, la troncal de pasillo, las dos cajas de escaleras completas en 4 tramos con descansos ($y = 7.00 \to 5.25 \to 3.50 \to 1.75 \to 0.00$ m) y las zonas seguras exteriores en Planta Baja.
   - Penalización biomecánica de descenso por escaleras con factor configurable $\text{stairCostFactor} = 1.6$.
   - Inflado geométrico de obstáculos según el radio del avatar ($r = 0.35$ m) y detección de constricción de pasillo.
5. **Multitud de Avatares y Snapping Vertical por Rayo:**
   - 5 avatares individuales con colores, nombres, velocidades y tiempos de reacción desfasados.
   - Sistema de *Ground Snapping* vertical por rayo descendente contra la geometría del edificio para ajuste continuo sobre peldaños y rampas con suavizado exponencial.
6. **Simulación de Corte de Energía (Blackout) e Iluminación de Emergencia:**
   - Atenuación de iluminación general al 18% para simular apagón en sismo o incendio.
   - Luces estroboscópicas de alarma con frecuencia de parpadeo calibrada a 1.5 Hz ($\le 2.0$ Hz) para cumplimiento de seguridad ocupacional.
