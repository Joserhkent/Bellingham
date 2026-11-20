# DEFENSA TÉCNICA - FASE 4: ANIMACIÓN ESQUELÉTICA Y GPU SKINNING

**Proyecto:** Gemelo Digital Inteligente del Pabellón de Informática - Universidad Nacional de Trujillo  
**Curso:** Computación Gráfica (2026)  
**Profesor:** Ing. José Luis Peralta Luján  
**Equipo de Desarrollo:**
1. Joserh Kent (Líder)
2. Jean Pierre
3. Joaquin Charcape
4. Alex Velasquez
5. Arnold Vasquez

**Fecha:** 20/11/2026  
**Estándar Gráfico:** C++17, OpenGL 3.3 Core Profile, GLSL `#version 330 core`, GLM, Assimp.

---

## 1. Fundamentación Teórica y Referencia Académica

El módulo de animación esquelética implementa la técnica estándar de la industria conocida como **Linear Blend Skinning (LBS)** ejecutada en el Vertex Shader mediante matrices de huesos (*GPU Skeletal Skinning*).

### Referencia Oficial del Curso: LearnOpenGL
- **Artículo Base:** *Skeletal Animation* (Guest Article 2020, Joey de Vries / Sascha Willems / Joey de Vries refactor).  
- **Licencia:** CC BY-NC 4.0 con atribución explícita en encabezados de código y en [docs/REFERENCIAS_LEARNOPENGL.md](file:///home/joserh-kent/Escritorio/proyectos/grafiK/docs/REFERENCIAS_LEARNOPENGL.md).
- **Correcciones y Mejoras Técnicas Propias Implementadas:**
  1. *Versión de GLSL:* El artículo original usa `#version 430 core`. Se adaptó rigurosamente a `#version 330 core` cumpliendo la restricción obligatoria del silabo.
  2. *Corrección de Ubicaciones de Atributos de Vértice:* En el código original de LearnOpenGL existe un desfase entre C++ (ubicaciones 3 y 4) y el shader (ubicaciones 5 y 6). En nuestro motor, las ubicaciones están estrictamente alineadas:
     - `location = 0`: Posición vec3 ($\mathbf{p}$)
     - `location = 1`: Normal vec3 ($\mathbf{n}$)
     - `location = 2`: Coordenadas UV vec2 ($\mathbf{uv}$)
     - `location = 3`: Color vec3 ($\mathbf{c}$)
     - `location = 4`: Tangente vec3 ($\mathbf{t}$)
     - `location = 5`: Bitangente vec3 ($\mathbf{b}$)
     - `location = 6`: IDs de huesos `ivec4` (`aBoneIds`, mediante `glVertexAttribIPointer`)
     - `location = 7`: Pesos de huesos `vec4` (`aWeights`, mediante `glVertexAttribPointer`)
  3. *Transformación Completa de Normales y Tangentes:* El tutorial original calcula una normal intermedia `mat3(boneMatrix) * norm` pero la ignora en el cálculo final de iluminación. En nuestro shader `shaders/model.vert`, tanto el vector de posición, como la normal y la tangente se transforman de forma completa y consistente con los mismos pesos de mezcla, garantizando iluminación Phong/Blinn-Phong y Normal Mapping físicamente correctos durante la deformación del modelo.
  4. *Optimización de Memoria en el Animator:* Se evitó la copia redundante de mapas de huesos en cada llamada recursiva observada en la implementación de referencia.

---

## 2. Anatomía del Esqueleto y Jerarquía Ósea (22 Articulaciones)

El silabo exige un avatar con **al menos 20 articulaciones funcionales**. Nuestro sistema implementa un esqueleto humanoide de **22 articulaciones**:

```mermaid
graph TD
    Pelvis["0: Pelvis (Root)"] --> Spine["1: Spine (Columna)"]
    Pelvis --> Thigh_L["13: Thigh_L (Muslo Izq)"]
    Pelvis --> Thigh_R["17: Thigh_R (Muslo Der)"]

    Spine --> Chest["2: Chest (Pecho / Tronco Superior)"]

    Chest --> Neck["3: Neck (Cuello)"]
    Chest --> Clavicle_L["5: Clavicle_L (Clavícula Izq)"]
    Chest --> Clavicle_R["9: Clavicle_R (Clavícula Der)"]

    Neck --> Head["4: Head (Cabeza)"]
    Head --> Jaw["21: Jaw (Mandíbula / Visemas)"]

    Clavicle_L --> UpperArm_L["6: UpperArm_L (Brazo Izq)"]
    UpperArm_L --> Forearm_L["7: Forearm_L (Antebrazo Izq)"]
    Forearm_L --> Hand_L["8: Hand_L (Mano Izq)"]

    Clavicle_R --> UpperArm_R["10: UpperArm_R (Brazo Der)"]
    UpperArm_R --> Forearm_R["11: Forearm_R (Antebrazo Der)"]
    Forearm_R --> Hand_R["12: Hand_R (Mano Der)"]

    Thigh_L --> Shin_L["14: Shin_L (Rodilla / Espinilla Izq)"]
    Shin_L --> Foot_L["15: Foot_L (Tobillo / Pie Izq)"]
    Foot_L --> Toe_L["16: Toe_L (Dedos Pie Izq)"]

    Thigh_R --> Shin_R["18: Shin_R (Rodilla / Espinilla Der)"]
    Shin_R --> Foot_R["19: Foot_R (Tobillo / Pie Der)"]
    Foot_R --> Toe_R["20: Toe_R (Dedos Pie Der)"]
```

### Tabla de Articulaciones y Cotas en Pose de Enlace (Bind Pose)

| ID | Articulación | Hueso Padre | Posición Local Relativa (m) | Posición Global en Modelo (m) | Función Anatómica |
|:--:|:---|:---|:---:|:---:|:---|
| 0 | `Pelvis` | *Ninguno (Raíz)* | $(0.00, 0.90, 0.00)$ | $(0.00, 0.90, 0.00)$ | Centro de masa y traslación corporal |
| 1 | `Spine` | `Pelvis` | $(0.00, 0.20, 0.00)$ | $(0.00, 1.10, 0.00)$ | Torsión lumbar y flexión abdominal |
| 2 | `Chest` | `Spine` | $(0.00, 0.19, 0.00)$ | $(0.00, 1.29, 0.00)$ | Respiración torácica y anclaje clavicular |
| 3 | `Neck` | `Chest` | $(0.00, 0.16, 0.00)$ | $(0.00, 1.45, 0.00)$ | Flexión e inclinación cervical |
| 4 | `Head` | `Neck` | $(0.00, 0.15, 0.00)$ | $(0.00, 1.60, 0.00)$ | Rotación de cabeza y dirección de mirada |
| 5 | `Clavicle_L` | `Chest` | $(+0.12, 0.05, 0.00)$ | $(+0.12, 1.34, 0.00)$ | Elevación y balanceo del hombro izq |
| 6 | `UpperArm_L` | `Clavicle_L` | $(+0.13, -0.04, 0.00)$ | $(+0.25, 1.30, 0.00)$ | Aducción / abducción / oscilación brazo izq |
| 7 | `Forearm_L` | `UpperArm_L` | $(0.00, -0.25, 0.00)$ | $(+0.25, 1.05, 0.00)$ | Flexión de codo izquierdo |
| 8 | `Hand_L` | `Forearm_L` | $(0.00, -0.25, 0.00)$ | $(+0.25, 0.80, 0.00)$ | Gesticulación de muñeca y palma izq |
| 9 | `Clavicle_R` | `Chest` | $(-0.12, 0.05, 0.00)$ | $(-0.12, 1.34, 0.00)$ | Elevación y balanceo del hombro der |
| 10 | `UpperArm_R` | `Clavicle_R` | $(-0.13, -0.04, 0.00)$ | $(-0.25, 1.30, 0.00)$ | Oscilación y defensa brazo derecho |
| 11 | `Forearm_R` | `UpperArm_R` | $(0.00, -0.25, 0.00)$ | $(-0.25, 1.05, 0.00)$ | Flexión de codo derecho |
| 12 | `Hand_R` | `Forearm_R` | $(0.00, -0.25, 0.00)$ | $(-0.25, 0.80, 0.00)$ | Gesticulación de muñeca y palma der |
| 13 | `Thigh_L` | `Pelvis` | $(+0.105, -0.05, 0.00)$ | $(+0.105, 0.85, 0.00)$ | Zancada femoral pierna izquierda |
| 14 | `Shin_L` | `Thigh_L` | $(0.00, -0.35, 0.00)$ | $(+0.105, 0.50, 0.00)$ | Flexión de rodilla izquierda |
| 15 | `Foot_L` | `Shin_L` | $(0.00, -0.40, 0.00)$ | $(+0.105, 0.10, 0.00)$ | Apoyo de talón y articulación tibiotarsiana |
| 16 | `Toe_L` | `Foot_L` | $(0.00, -0.08, +0.10)$ | $(+0.105, 0.02, +0.10)$ | Impulso metatarsiano de marcha |
| 17 | `Thigh_R` | `Pelvis` | $(-0.105, -0.05, 0.00)$ | $(-0.105, 0.85, 0.00)$ | Zancada femoral pierna derecha |
| 18 | `Shin_R` | `Thigh_R` | $(0.00, -0.35, 0.00)$ | $(-0.105, 0.50, 0.00)$ | Flexión de rodilla derecha |
| 19 | `Foot_R` | `Shin_R` | $(0.00, -0.40, 0.00)$ | $(-0.105, 0.10, 0.00)$ | Apoyo de talón derecho |
| 20 | `Toe_R` | `Foot_R` | $(0.00, -0.08, +0.10)$ | $(-0.105, 0.02, +0.10)$ | Impulso metatarsiano derecho |
| 21 | `Jaw` | `Head` | $(0.00, -0.09, +0.08)$ | $(0.00, 1.51, +0.08)$ | Animación facial, sobresalto y visemas TTS |

---

## 3. Formulación Matemática de Linear Blend Skinning (LBS)

### 3.1. Concatenación Jerárquica de Transformaciones
Para cualquier articulación $j$ en el árbol esquelético, su matriz de transformación global en el instante de tiempo $t$ se obtiene acumulando recursivamente las transformaciones locales desde la raíz:

$$G_j(t) = G_{\text{padre}(j)}(t) \cdot L_j(t)$$

Donde la transformación local del hueso $L_j(t)$ se computa interpolando las pistas de animación de traslación $T_j(t)$, rotación cuaterniónica $R_j(t)$ y escala $S_j(t)$:

$$L_j(t) = T_j(t) \cdot R_j(t) \cdot S_j(t)$$

### 3.2. Matriz Inversa de Pose de Enlace (Inverse Bind Pose Matrix)
Cada vértice original $\mathbf{p}$ de la malla fue modelado en espacio de objeto respecto al origen del modelo en la pose neutral (*Bind Pose*). Para que una articulación $j$ lo mueva correctamente, primero debemos trasladar el vértice desde el espacio de objeto al espacio local de la articulación mediante su matriz de offset $B_j^{-1}$:

$$B_j^{-1} = \left( G_{j, \text{rest}} \right)^{-1}$$

En nuestro diseño, al estar la pose neutral definida con rotaciones identidad y traslaciones puras $P_j$:

$$B_j^{-1} = \begin{bmatrix} 1 & 0 & 0 & -P_{j,x} \\ 0 & 1 & 0 & -P_{j,y} \\ 0 & 0 & 1 & -P_{j,z} \\ 0 & 0 & 0 & 1 \end{bmatrix}$$

### 3.3. Matriz Final de Skinning
La matriz final de transformación que se envía a la GPU en el arreglo `finalBonesMatrices[j]` es:

$$M_j(t) = G_j(t) \cdot B_j^{-1}$$

> [!NOTE]
> En la pose neutral de enlace ($t = \text{rest}$):  
> $$M_j(\text{rest}) = G_{j, \text{rest}} \cdot \left( G_{j, \text{rest}} \right)^{-1} = \mathbf{I}_{4 \times 4}$$  
> Esto garantiza matemáticamente que cuando el modelo no está animado o se encuentra en reposo absoluto, los vértices no sufren deformación espuria. Este principio se audita estrictamente en el test unitario `test_rest_pose_identity()`.

### 3.4. Mezcla Lineal en el Vertex Shader (GPU Skinning)
En el Vertex Shader (`shaders/model.vert`), cada vértice $\mathbf{p}$ está influenciado por hasta $K = 4$ huesos con identificadores $b_k \in [0, 99]$ y pesos $w_k \in [0, 1]$ con la condición de partición de la unidad:

$$\sum_{k=0}^{K-1} w_k = 1.0$$

La posición deformada $\mathbf{p}_{\text{skin}}$, la normal $\mathbf{n}_{\text{skin}}$ y la tangente $\mathbf{t}_{\text{skin}}$ se computan en paralelo en la GPU mediante:

$$\mathbf{p}_{\text{skin}} = \sum_{k=0}^{K-1} w_k \cdot \left( M_{b_k} \cdot \begin{bmatrix} \mathbf{p} \\ 1 \end{bmatrix} \right)$$

$$\mathbf{n}_{\text{skin}} = \sum_{k=0}^{K-1} w_k \cdot \left( \text{mat3}(M_{b_k}) \cdot \mathbf{n} \right)$$

$$\mathbf{t}_{\text{skin}} = \sum_{k=0}^{K-1} w_k \cdot \left( \text{mat3}(M_{b_k}) \cdot \mathbf{t} \right)$$

---

## 4. Interpolación de Keyframes: LERP y SLERP

Para garantizar fluidez visual independiente de la tasa de cuadros por segundo (*framerate independence*), el tiempo de animación $t_{\text{anim}}$ se interpola continuamente entre keyframes discretos.

### 4.1. Factor de Escala Temporal
Dados dos keyframes temporales $t_0$ y $t_1$ tales que $t_0 \le t_{\text{anim}} < t_1$, el factor normalizado $\alpha$ se define como:

$$\alpha = \frac{t_{\text{anim}} - t_0}{t_1 - t_0}, \quad \alpha \in [0, 1]$$

### 4.2. Interpolación Lineal (LERP) para Traslación y Escala
$$\mathbf{pos}(t) = (1 - \alpha)\mathbf{pos}_0 + \alpha \mathbf{pos}_1$$

$$\mathbf{scale}(t) = (1 - \alpha)\mathbf{scale}_0 + \alpha \mathbf{scale}_1$$

### 4.3. Interpolación Esférica (SLERP) para Rotación Cuaterniónica
Para evitar el fenómeno de *gimbal lock* y asegurar una velocidad angular uniforme a lo largo del arco geodésico de la hiperesfera $S^3$, las orientaciones se representan mediante cuaterniones unitarios $q = (w, x, y, z)$.

Sean $q_0$ y $q_1$ dos orientaciones clave. Si $q_0 \cdot q_1 < 0$, se invierte $q_1 \leftarrow -q_1$ para tomar la ruta más corta sobre la esfera. El ángulo $\theta$ entre ambos cuaterniones es:

$$\cos \theta = q_0 \cdot q_1$$

La fórmula analítica de SLERP implementada mediante `glm::slerp` es:

$$\text{slerp}(q_0, q_1, \alpha) = \frac{\sin((1 - \alpha)\theta)}{\sin \theta} q_0 + \frac{\sin(\alpha \theta)}{\sin \theta} q_1$$

El cuaternión resultante se normaliza rigurosamente con `glm::normalize()` antes de convertirse a matriz $3 \times 3$ / $4 \times 4$ mediante la fórmula de Rodrigues-Euler (`glm::toMat4`).

---

## 5. Batería de 4 Clips de Animación Requeridos

De acuerdo con el requisito 5 del silabo, se implementaron 4 clips procedurales completos y continuos para el esqueleto de 22 huesos:

```
+-----------------------------------------------------------------------------------+
| CLIP 1: REPOSO (Idle)                                                             |
| - Duración: 2.0 s (50 ticks a 25 fps)                                             |
| - Movimientos:                                                                    |
|   * Pecho (Chest): Expansión y contracción respiratoria (+1.8° a -1.2° pitch)     |
|   * Columna (Spine): Micro-desplazamiento vertical (+0.008 m)                     |
|   * Cabeza (Head): Exploración visual sutil (+2.0° yaw)                           |
|   * Brazos: Balanceo pasivo en reposo (+1.5° roll)                                |
+-----------------------------------------------------------------------------------+
| CLIP 2: MARCHA / DESPLAZAMIENTO (Walk)                                            |
| - Duración: 1.0 s ciclo completo de zancada (30 ticks a 30 fps)                   |
| - Movimientos:                                                                    |
|   * Muslos (Thigh_L / Thigh_R): Oscilación de zancada en antifase (+25° a -22°)   |
|   * Rodillas (Shin_L / Shin_R): Flexión de despegue y avance (+45° knee flexion)  |
|   * Brazos (UpperArm_L / UpperArm_R): Contrafase natural cruzada (+20° a -20°)    |
|   * Codos (Forearm_L / Forearm_R): Flexión anatómica constante (15° a 25°)        |
|   * Pelvis: Rebote vertical bípedo (+0.02 m a doble frecuencia) y roll pélvico    |
|   * Columna (Spine): Contratorsión de balance (+3° yaw)                           |
+-----------------------------------------------------------------------------------+
| CLIP 3: GIRO (Turn)                                                               |
| - Duración: 1.0 s ciclo de paso circular                                          |
| - Movimientos:                                                                    |
|   * Pelvis y Tronco: Torsión en yaw (+18° a -5°)                                  |
|   * Cabeza (Head): Anticipación direccional del campo de visión (+25° yaw)        |
|   * Piernas: Pasos alternantes de pivoteo lateral (+12° pitch/yaw)                |
+-----------------------------------------------------------------------------------+
| CLIP 4: REACCIÓN ANTE EMERGENCIA (Alert)                                          |
| - Duración: 1.5 s postura defensiva de alarma                                     |
| - Movimientos:                                                                    |
|   * Pelvis: Descenso inmediato a postura defensiva en flexión (-0.06 m crouch)    |
|   * Pecho (Chest): Tensión e inclinación anterior (-6° pitch)                     |
|   * Brazos (UpperArm L/R): Elevación en guardia protectora (+42° pitch, ±22° roll)|
|   * Antebrazos (Forearm L/R): Flexión defensiva cerrada (+65° elbow flex)         |
|   * Cabeza (Head): Escaneo veloz izquierda (+28°) -> derecha (-28°) -> centro     |
|   * Mandíbula (Jaw): Jadeo / sobresalto de alarma (-10° apertura bucal)           |
+-----------------------------------------------------------------------------------+
```

### Transiciones Suaves (Cross-Fading / Blending)
Para evitar cortes abruptos entre clips (por ejemplo, pasar de caminar a detenerse o entrar en alerta), la clase `Animator` implementa un mezclador temporal de interpolación:

$$M_{\text{blend}}(t) = (1 - \beta) M_{\text{prev}}(t_{\text{prev}}) + \beta M_{\text{curr}}(t_{\text{curr}})$$

Donde $\beta = \text{clamp}(t_{\text{timer}} / t_{\text{duration}}, 0, 1)$ con un tiempo de mezcla predeterminado de $0.20\text{ s}$.

---

## 6. Control Manual y Autónomo

El sistema satisface plenamente la exigencia del silabo de permitir **control manual y autónomo**:

1. **Modo Autónomo (A\* Evacuación Inteligente):**
   - Los avatares siguen la ruta de mínima distancia calculada por el grafo de navegación A\* desde el Piso 3 hasta la Planta Baja.
   - En movimiento, el avatar activa automáticamente el clip de `Walk`, adaptando la velocidad de reproducción de la animación a su velocidad física ($v = \text{speed} / 2.5$).
   - Al detenerse en su destino o pausar, conmuta automáticamente a `Idle`.
   - Al sonar la alarma de evacuación o activarse la máquina de emergencia (`F`/`E`), los avatares reproducen el clip de `Alert` durante su tiempo de retardo de reacción individual antes de iniciar la marcha.
2. **Modo Manual en Tercera Persona (Player Character Mode):**
   - Al pulsar la tecla `C` (o el botón en el Game HUD), la cámara pasa a modo `SEGUIMIENTO` y toma el control directo del avatar líder (`Joserh Kent`).
   - El usuario desplaza al avatar en 3D mediante las teclas `W`, `A`, `S`, `D`.
   - El avatar rota suavemente en la dirección del desplazamiento y reproduce la animación de `Walk`.
   - Las colisiones físicas contra muros, columnas y peldaños de escalera se resuelven en tiempo real mediante `g_PlayerCollision`.
   - La tecla `R` permite disparar manualmente la animación de `Alert` (guardia defensiva).
   - El Game HUD permite cambiar manualmente a cualquiera de los 4 clips con un solo clic.

---

## 7. Batería de Pruebas Automatizadas

El ejecutable `test_skeletal_animation` (integrado en el `CMakeLists.txt`) somete al subsistema a 5 grupos de pruebas exhaustivas:
1. `test_skeletal_hierarchy`: Audita las 22 articulaciones, topología jerárquica y conexiones padre-hijo.
2. `test_rest_pose_identity`: Demuestra que $G_{\text{rest}} \cdot B^{-1} = \mathbf{I}_{4 \times 4}$ con error residual menor a $10^{-5}$.
3. `test_slerp_interpolation`: Comprueba que SLERP genera cuaterniones unitarios exactos y reproduce rotaciones de $45^\circ$ a $\alpha = 0.5$.
4. `test_procedural_animation_clips`: Valida la existencia, duración y ausencia de `NaN`/infinitos en los 4 clips procedurales y prueba transiciones *cross-fade*.
5. `test_vertex_skinning_weights`: Confirma que los pesos de los vértices humanoides están normalizados ($\sum w_i = 1.0$) y que la deformación reproduce la posición original en $t=0$.

Resultado de la ejecución:
```
========================================================
[TEST] Bateria de Pruebas: Animacion Esqueletica y GPU Skinning (Fase 4)
========================================================
[Test 1] Verificacion de Jerarquia Osea de 22 Articulaciones...
  -> 22 articulaciones funcionales verificadas en topologia jerarquica. PASO.
[Test 2] Verificacion de Pose de Enlace (Bind Pose * Offset = Identidad)...
  -> M* = G_rest * B^-1 = Identidad para todos los 22 huesos (error < 1e-5). PASO.
[Test 3] Verificacion de Interpolacion de Rotacion SLERP y Posicion LERP...
  -> SLERP de cuaterniones y LERP de traslacion exactos. PASO.
[Test 4] Verificacion de los 4 Clips de Animacion (Reposo, Marcha, Giro, Reaccion)...
  -> 4 clips procedurales y transiciones cross-fade operativas al 100%. PASO.
[Test 5] Verificacion de Asignacion y Normalizacion de Pesos de Skinning...
  -> Pesos de skinning normalizados sum(w_i)=1.0 y transformacion exacta en GPU skinning. PASO.

>>> TODOS LOS TESTS DE ANIMACION ESQUELETICA (FASE 4) PASARON SATISFACTORIAMENTE <<<
```
