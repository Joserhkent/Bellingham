# Registro de Referencias Externas y Análisis de Licencias

**Proyecto:** Gemelo Digital Inteligente (Computación Gráfica 2026, UNT)  
**Profesor:** Ing. José Luis Peralta Luján  
**Equipo:** Joserh Kent (Líder), Jean Pierre, Joaquin Charcape, Alex Velasquez, Arnold Vasquez  
**Ubicación local de auditoría (solo lectura):** `~/refs/` (fuera del repositorio)

---

## 1. Política de Uso y Reglas de Licenciamiento

1. **Aislamiento de Código:** Ningún repositorio externo se incluye directamente en el repositorio del proyecto ni se copia de manera descontrolada. Todos los repositorios de consulta residen en `~/refs/` exclusivamente para estudio arquitectónico y matemático.
2. **Desarrollo Propio del Motor y Shaders:** El motor de renderizado C++17, la arquitectura de pipeline matricial, las estructuras matemáticas (BVH, AABB, Ray Casting Möller-Trumbore) y todos los shaders GLSL 330 core son y seguirán siendo programados íntegramente por el equipo de desarrollo.
3. **Compatibilidad de Licencias:**
   - **Permisivas (MIT, Apache-2.0, BSD-3):** Se pueden adaptar algoritmos y estructuras con atribución explícita en encabezados.
   - **Copyleft Débil (LGPL-3.0):** Solo enlace dinámico o consulta de formulación matemática; no mezclar código fuente para evitar contagio del código del proyecto.
   - **Copyleft Fuerte (GPL):** Prohibido el copiado directo de código. Únicamente estudio de principios matemáticos y formulación conceptual.
   - **Educativa / No Comercial (CC BY-NC 4.0):** Cita obligatoria con autor y URL según Joey de Vries / LearnOpenGL.

---

## 2. Matriz de Repositorios de Referencia

| Repositorio | URL Oficial | Licencia | Componente Evaluado | Qué se Aprendió | Qué se Adapta al Proyecto |
|---|---|---|---|---|---|
| **LearnOpenGL** | `JoeyDeVries/LearnOpenGL` | CC BY-NC 4.0 | Animación Esquelética y Scene Graph | Estructura de `BoneInfo`, mapeo jerárquico de nodos con `aiNodeAnim`, interpolación de quaternions (SLERP) y matrices de offset $M_{\text{offset}} = B^{-1}$. | Adaptación de la jerarquía de huesos y el buffer de matrices `uniform mat4 finalBonesMatrices[100]` en shaders GLSL propios con atribución a Joey de Vries. |
| **Assimp** | `assimp/assimp` | BSD-3-Clause | Carga de jerarquías óseas y morph targets | Extracción de pesos `aiVertexWeight` y asignación de hasta 4 influencias por vértice (`m_BoneIDs`, `m_Weights`). Manejo de mallas glTF/FBX y animación por keyframes. | Algoritmo de mapeo de nombres de articulaciones a IDs compactos para pasar datos eficientes a OpenGL mediante atributos `glVertexAttribIPointer`. |
| **Whisper.cpp** | `ggerganov/whisper.cpp` | MIT | Inferencia STT local offline | Inferencia de Speech-to-Text en C++ puro sin dependencias externas pesadas, con cuantización de modelos pequeños (tiny/base) para ejecución local en CPU/GPU a baja latencia. | Arquitectura de captura de buffers de audio PCM en tiempo real (16 kHz mono) y despacho de transcripción textual asíncrona para la Fase 6 en rama paralela. |
| **Vosk-API** | `alphacep/vosk-api` | Apache-2.0 | STT local por gramática restringida | Modelo acústico basado en Kaldi con grafos de gramática fija (`grammar JSON`), ideal para reconocer conjuntos definidos de comandos militares/emergencia con 0% alucinaciones. | Definición del autómata de estados de los 10 comandos de voz obligatorios del docente para validación determinista. |
| **Piper** | `rhasspy/piper` | MIT | Síntesis Text-to-Speech (TTS) local | Síntesis neuronal de voz ultrarrápida (tiempo real en CPU) basada en VITS y exportación de muestras PCM en español neutro con marcas de fonemas. | Subsistema de generación de voz en español para que los avatares respondan audiblemente a las órdenes del docente. |
| **RVO2** | `snape/RVO2` | Apache-2.0 | Evitación Recíproca de Colisiones (ORCA) | Formulación matemática de Optimal Reciprocal Collision Avoidance en 2D/3D mediante programación lineal para navegación de multitudes sin congestión artificial. | Modelo de separación de agentes para la Fase 5: cálculo de velocidades admisibles tangenciales para que los 5 integrantes no colisionen al evacuar por pasillos y puertas. |
| **JuPedSim** | `PedestrianDynamics/jupedsim` | LGPL-3.0 | Dinámica de evacuación y peatones | Modelos microscópicos de evacuación (Social Force Model de Helbing y Generalized Centrifugal Force Model). Comportamiento en cuellos de botella y escaleras. | Parámetros físicos de velocidad de marcha en escaleras ($v_{\text{des}} \approx 0.6 \cdot v_{\text{horiz}}$) y tiempos de reacción ante alarma para alimentar el motor de métricas experimentales. |
| **Rhubarb Lip Sync** | `DanielSWolf/rhubarb-lip-sync` | MIT | Mapeo fonema $\to$ visema | Análisis de onda de audio o transcripción fonética y mapeo automático a 9 visemas estándar de la industria (A, B, C, D, E, F, G, H, X) con transiciones suaves. | Tabla de visemas para animación labial en la Fase 6: articulación mandibular (hueso `Jaw_Bone` o blend shapes de apertura de boca). |

---

## 3. Atribución Específica de Animación Esquelética (LearnOpenGL)

- **Autor Original:** Joey de Vries (LearnOpenGL)
- **Capítulo de Referencia:** [LearnOpenGL - Skeletal Animation](https://learnopengl.com/Guest-Articles/2020/Skeletal-Animation)
- **Licencia:** Creative Commons Attribution-NonCommercial 4.0 International (CC BY-NC 4.0)
- **Notas de Implementación:**
  - El cálculo del skinning en GPU se ejecuta dentro de nuestro vertex shader con `#version 330 core`.
  - La interpolación de traslaciones se realiza con `glm::mix` (LERP).
  - La interpolación de rotaciones se realiza con `glm::slerp` sobre cuaterniones unitarios `glm::quat`.
  - La interpolación de escalas se realiza con `glm::mix`.
  - Los huesos se indexan en un arreglo estático `uniform mat4 finalBonesMatrices[100]` con un máximo de 4 influencias ponderadas $\sum_{i=0}^3 w_i = 1.0$.

---

## 4. Arquitectura de Cámara en Tercera Persona y Prevención de Oclusión (GTA V / Unreal Engine SpringArm)

- **Referencias de Estudio:** RAGE Engine (Rockstar Advanced Game Engine - Grand Theft Auto V / VI) y `USpringArmComponent` de Unreal Engine 5.
- **Problema de Oclusión Resuelto:** En entornos arquitectónicos interiores con habitaciones y pasillos estrechos, una cámara fija a $d=4.0\text{ m}$ atraviesa muros hacia habitaciones contiguas o el exterior si el personaje se acerca a una pared.
- **Solución Implementada en grafiK:**
  1. **Haz de Sondas Volumétricas:** Se proyectan 5 rayos colineales/paralelos (sonda central en cabeza/pecho del avatar, sonda superior para vigas/techos, sonda inferior para gradas, y dos laterales para marcos de puertas).
  2. **Detección BVH de Impactos:** Se evalúa la distancia de impacto más cercana $t_{\text{min}}$ contra la geometría del edificio en tiempo $O(\log N)$.
  3. **Margen de Seguridad de Recorte:** Se aplica $d_{\text{segura}} = \max(0.40\text{ m}, t_{\text{min}} - 0.22\text{ m})$, superando holgadamente el plano cercano `NearPlane = 0.10 m` para que los planos de recorte nunca visualicen el reverso de los muros.
  4. **Dinámica Asimétrica de Resorte:**
     - *Compresión Instantánea:* Ante un muro cercano, la cámara se repliega en 0 fotogramas para eliminar el parpadeo de pared.
     - *Descompresión Exponencial Amortiguada:* Al regresar a un espacio abierto, la distancia se expande suavemente mediante $d(t) = \text{lerp}(d, d_{\text{nominal}}, 1 - e^{-8.0 \cdot \Delta t})$.
  5. **Selector Dinámico de Integrantes (Character Switcher):** Inspirado en la rueda de personajes de GTA V, permite transferir el foco de cámara y el control manual WASD inmediatamente a cualquiera de los 5 integrantes del equipo ([5]-[9] o [X]), manteniendo su estado de navegación física y replanning de evacuación.
