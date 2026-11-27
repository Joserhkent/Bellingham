# Guía de Defensa: Fase 3b - Entorno Real y Simulación Multi-Nivel

**Módulo:** Geometría Real del Pabellón de Informática UNT (Piso 3 + Escaleras a Planta Baja), Grafo de Escena, Frustum Culling y Evacuación 3D  
**Fecha:** 19 de Noviembre de 2026  
**Autores:** Joserh Kent (Líder), Jean Pierre, Joaquin Charcape, Alex Velasquez, Arnold Vasquez  
**Docente Evaluador:** Ing. José Luis Peralta Luján  
**Referencia Oficial del Curso:** [LearnOpenGL](https://learnopengl.com) (Joey de Vries y Six Jonathan)

---

## 1. ¿Qué hace este módulo?

Este módulo consolida la representación arquitectónica tridimensional fidedigna del Pabellón de Informática de la UNT y extiende el motor gráfico para gestionar escenas complejas multi-nivel:
1. **Entorno Arquitectónico Multi-Nivel Fidedigno:**
   - **Planta Baja y Explanada ($y = 0.00$ a $0.30$ m):** Superficie de terreno circundante de $77.28 \times 38.45$ m con Zona Segura de Encuentro exterior delimitada ($16 \times 8$ m).
   - **Bloque Envolvente Pisos 1 y 2 ($y = 0.00$ a $6.75$ m):** Base estructural de $69.28 \times 22.90$ m que sostiene el tercer nivel.
   - **Losa de Piso 3 ($y = 6.75$ a $7.00$ m):** Forjado estructural de hormigón armado de $0.25$ m de espesor.
   - **Tercer Piso ($y = 7.00$ a $9.80$ m):** Pasillo longitudinal central (ancho $2.40$ m), fachadas perimetrales con antepecho de ventana a $1.10$ m, y 6 ambientes funcionales (Lab 1 Sistemas, Lab 2 Redes, Lab 3 IA y Gráficos, Servidores, Sala Docentes y Aula de Grados) con tabiques divisorios y vanos de puertas recortados a altura reglamentaria de $2.10$ m.
   - **Cubierta y Parapeto ($y = 9.80$ a $11.05$ m):** Losa de techo de $0.25$ m de espesor y parapeto de seguridad perimetral de $1.00$ m.
   - **Escaleras Completas Este y Oeste ($y = 7.00 \to 0.00$ m):** Descenso en 4 tramos por cada escalera con descansos intermedios en cotas $y = 5.25, 3.50, 1.75$ m y salida a rasante en $y = 0.00$ m.
2. **Grafo de Escena Jerárquico (Scene Graph):**
   - Implementación del artículo de Six Jonathan en LearnOpenGL.
   - Relaciones padre-hijo entre entidades con propagación de transformaciones afines, evaluación perezosa (`m_isDirty`) y cálculo jerárquico de cajas AABB mundiales.
3. **Frustum Culling Analítico (Gribb-Hartmann):**
   - Extracción de los 6 planos del volumen de visión a partir de la matriz combinada $M = P \cdot V$.
   - Descarte en CPU de objetos fuera del campo visual mediante la prueba del P-vertex del AABB, con telemetría en vivo en el Inspector ImGui.
4. **Evacuación Vertical 3D y Snapping por Rayo:**
   - Grafo de 37 nodos que conecta las aulas del Piso 3 con la Zona Segura de Planta Baja.
   - A* tridimensional con heurística euclidiana y factor de penalización de escaleras $\text{stairCostFactor} = 1.6$.
   - *Ground Snapping* vertical que proyecta un rayo descendente desde cada avatar contra la geometría del edificio para deslizar suavemente los pies sobre los descansos y peldaños.
5. **Iluminación Calibrada, Blackout y Corrección Gamma:**
   - Luz solar con acimut orientado a $130^\circ$ (rumbo real de la fachada).
   - Mapa de sombras de $4096 \times 4096$ con cobertura ortográfica de $[-45, 45] \times [-25, 25]$ m.
   - Simulación de corte de energía (Modo Blackout) con reducción de visibilidad al $22.5\%$ y alarmas estroboscópicas a 1.5 Hz.
   - Corrección gamma analítica $2.2$ (`pow(color, 1.0/2.2)`) y 4x MSAA activo.

---

## 2. Explicación Matemática para la Defensa

### 2.1. Extracción de Planos del Frustum (Gribb-Hartmann)
A partir de la matriz de vista-proyección $\mathbf{M} = \mathbf{P} \cdot \mathbf{V} \in \mathbb{R}^{4 \times 4}$, cualquier punto en espacio de recorte $\mathbf{p}_{\text{clip}} = \mathbf{M} \mathbf{p}_{\text{world}}$ debe cumplir las desigualdades de inclusión:
$$-w \le x \le w, \quad -w \le y \le w, \quad -w \le z \le w$$
Desglosando cada coordenada $x, y, z, w$ como producto punto entre las filas $\mathbf{r}_1, \mathbf{r}_2, \mathbf{r}_3, \mathbf{r}_4$ de $\mathbf{M}$ y el vector homogéneo $\mathbf{p} = (x, y, z, 1)^T$:
- **Plano Izquierdo:** $\mathbf{r}_4 + \mathbf{r}_1$
- **Plano Derecho:** $\mathbf{r}_4 - \mathbf{r}_1$
- **Plano Inferior:** $\mathbf{r}_4 + \mathbf{r}_2$
- **Plano Superior:** $\mathbf{r}_4 - \mathbf{r}_2$
- **Plano Cercano (Near):** $\mathbf{r}_4 + \mathbf{r}_3$
- **Plano Lejano (Far):** $\mathbf{r}_4 - \mathbf{r}_3$

Para obtener la ecuación normalizada del plano $\vec{n} \cdot \mathbf{p} + d = 0$, dividimos los coeficientes $(A, B, C, D)$ entre la norma del vector normal:
$$\vec{n} = \frac{(A, B, C)}{\sqrt{A^2 + B^2 + C^2}}, \quad d = \frac{D}{\sqrt{A^2 + B^2 + C^2}}$$

### 2.2. Prueba de Intersección AABB vs Frustum (P-Vertex)
Para determinar si una caja delimitadora con límites $[\mathbf{b}_{\min}, \mathbf{b}_{\max}]$ está fuera de un plano del frustum, evaluamos su vértice extremo más favorable en la dirección de la normal $\vec{n}$ (el llamado **P-vertex** $\mathbf{p}^*$):
$$p^*_i = \begin{cases} b_{\max, i} & \text{si } n_i \ge 0 \\ b_{\min, i} & \text{si } n_i < 0 \end{cases} \quad \text{para } i \in \{x, y, z\}$$
Si la distancia con signo del P-vertex al plano es negativa:
$$\vec{n} \cdot \mathbf{p}^* + d < 0$$
entonces **toda la caja delimitadora se encuentra en el semiespacio exterior** de dicho plano y puede ser descartada de inmediato (*Culled*), ahorrando el envío de comandos de dibujo a la GPU.

### 2.3. Jerarquía del Grafo de Escena
Para un nodo con transformación local $\mathbf{T}_{\text{local}} = \mathbf{T}(\mathbf{t}) \cdot \mathbf{R}(\mathbf{r}) \cdot \mathbf{S}(\mathbf{s})$, su matriz de mundo viene dada inductivamente por:
$$\mathbf{M}_{\text{world}}^{(i)} = \mathbf{M}_{\text{world}}^{(\text{parent})} \cdot \mathbf{M}_{\text{local}}^{(i)}$$
Donde la raíz tiene $\mathbf{M}_{\text{world}}^{(\text{root})} = \mathbf{M}_{\text{local}}^{(\text{root})}$. Cuando una entidad padre cambia de posición o rotación, su bandera `m_isDirty` se marca como verdadera y se propaga recursivamente a sus hijos en $O(k)$, recalculándose solo cuando se solicita `getWorldMatrix()`.

### 2.4. A\* Tridimensional y Penalización Biomecánica en Escaleras
El algoritmo A\* minimiza la función de evaluación $f(n) = g(n) + h(n)$ en un espacio métrico tridimensional:
1. **Heurística Tridimensional:**
   $$h(n) = \|\mathbf{p}_n - \mathbf{p}_{\text{goal}}\|_2 = \sqrt{(x_n - x_g)^2 + (y_n - y_g)^2 + (z_n - z_g)^2}$$
   Al ser la distancia euclidiana en línea recta menor o igual a cualquier camino transitable sobre la malla, $h(n)$ es estrictamente **admisible** ($h(n) \le d^*(n, \text{goal})$) y **consistente**, garantizando que el primer camino encontrado hacia la Zona Segura es óptimo.
2. **Costo de Arista en Escaleras:**
   $$c(u, v) = \begin{cases} \|\mathbf{p}_u - \mathbf{p}_v\|_2 & \text{en pasillo horizontal} \\ \|\mathbf{p}_u - \mathbf{p}_v\|_2 \cdot \gamma_{\text{stair}} & \text{en tramos de escalera} \end{cases}$$
   Donde $\gamma_{\text{stair}} = 1.6$ modela el esfuerzo biomecánico adicional y la reducción de velocidad al descender gradas respecto a la marcha en plano horizontal.

### 2.5. Suavizado Exponencial de Ground Snapping
La altura del avatar sobre peldaños y rampas se actualiza en cada cuadro mediante la ecuación diferencial de decaimiento exponencial discretizada:
$$y(t + \Delta t) = y(t) + (1 - e^{-\lambda \Delta t}) \cdot (y_{\text{ground}} - y(t))$$
Donde $\lambda = 14.0\text{ s}^{-1}$ asegura que el avatar responda en menos de $0.15$ s al descender un escalón, evitando saltos discontinuos o penetraciones en la geometría.

---

## 3. Demostración en Vivo durante la Sustentación

1. **Demostración de Frustum Culling:**
   - Abrir el panel `2. Visualizaciones y Viewports (Fase 2.c)` en el Inspector ImGui.
   - Mostrar los contadores en tiempo real: `CPU Procesados: 3`, `Enviados a GPU: 3`, `Descartados: 0`.
   - Rotar la cámara en modo Libre (WASD) alejándose de una entidad o girando 180°: observar en vivo cómo el contador de descartados sube y la barra de progreso indica el porcentaje descartado, sin sobrecargar la GPU.
2. **Demostración del Modo Blackout y Visibilidad:**
   - En la sección `7. Iluminación, Sombras y Emergencia`, marcar el checkbox `Modo Blackout (Corte de Energía)`.
   - Observar cómo la visibilidad escénica pasa de **100.0% (Normal)** a **22.5% (Blackout)**, el edificio atenúa su iluminación general al 18% y las luces rojas estroboscópicas de alarma continúan guiando a los avatares.
3. **Control del Acimut Solar:**
   - Desplegar `Luz Direccional Exterior (Sol)`.
   - Mover el deslizador `Acimut Solar` de $0^\circ$ a $360^\circ$: observar cómo las sombras dinámicas de $4096 \times 4096$ proyectadas por la cubierta, fachadas y columnas rotan físicamente sobre la explanada y los descansos.
4. **Simulación de Evacuación Completa Multi-Nivel:**
   - Presionar `DISPARAR ALERTA (F)` y luego `INICIAR EVACUACIÓN (F)`.
   - Activar el modo de cámara `2: SEGUIMIENTO` y seleccionar a `Joserh Kent (Líder)`.
   - Observar cómo el avatar sale del Lab 3 (Piso 3, $y = 7.00$ m), recorre el pasillo longitudinal, ingresa a la caja de escaleras Oeste, desciende los 4 tramos inclinados adaptando su altura en tiempo real mediante *Ground Snapping*, cruza la puerta de salida de Planta Baja ($y = 0.00$ m) y arriba a la Zona Segura exterior, registrándose como evacuado.

---

## 4. Preguntas Probables del Docente y Cómo Responderlas

### Pregunta 1: "¿Por qué extraen los planos del frustum desde la matriz View-Projection en lugar de calcularlos en espacio de vista o de cámara?"
**Respuesta:**  
"Utilizamos el método de Gribb-Hartmann documentado en LearnOpenGL porque extrae los 6 planos directamente en **espacio de mundo** a partir de las filas de la matriz combinada $\mathbf{M} = \mathbf{P} \cdot \mathbf{V}$. Si lo hiciéramos en espacio de vista, tendríamos que transformar las cajas delimitadoras AABB de todas las entidades del mundo al espacio de vista en cada cuadro, lo cual requeriría multiplicar 8 vértices por la matriz de vista por cada objeto ($8 \times \text{entidades}$). Al extraer los planos en espacio de mundo una sola vez por cuadro, evaluamos directamente el AABB mundial con la prueba del P-vertex con apenas un producto punto y una suma por plano, maximizando el rendimiento del motor gráfico."

### Pregunta 2: "¿Cómo garantizan que la selección por rayo (Ray Casting) y la validación de aristas sigan siendo rápidas con un edificio de 884 triángulos y 10 sub-mallas?"
**Respuesta:**  
"En lugar de iterar linealmente sobre todos los triángulos ($O(N)$), construimos un árbol jerárquico de volúmenes envolventes **BVH (Bounding Volume Hierarchy)** sobre la malla. El árbol particiona el espacio por la mediana espacial del eje mayor (*Spatial Median Split*) hasta llegar a nodos hoja con un máximo de 8 triángulos. Las pruebas de intersección descienden en $O(\log N)$. En nuestra auditoría espacial automatizada (`test_bvh_performance`), registramos una reducción neta del 95.5% en pruebas de intersección y una aceleración algorítmica observada de **22.23×** respecto al método lineal."

### Pregunta 3: "¿Cómo definieron las cotas del edificio si aún no se ha completado el levantamiento métrico con cinta y distanciómetro?"
**Respuesta:**  
"Todas las dimensiones del pabellón han sido etiquetadas de forma estricta y transparente en `assets/data/pabellon_piso3.json` según su origen. La longitud total de 69.28 m, el ancho de 22.90 m y la orientación de 130° provienen de mediciones satelitales calibradas por el líder Joserh Kent con categoría `'estimado (mapa)'`. La altura de piso a piso de 3.50 m (Piso 3 en cota +7.00 m) está etiquetada como `'estimado (memoria)'`. El resto de cotas paramétricas de tabiquería y vanos están marcadas como `'SUPUESTO DEL AGENTE'`, y el modelo tridimensional se presenta tanto en el Inspector como en el código con la leyenda obligatoria **'PROVISIONAL, no entregable'**, a la espera de la ejecución del kit de campo con la guía de medición."

### Pregunta 4: "¿Por qué en Blinn-Phong el brillo especular no se duplica artificialmente respecto a Phong?"
**Respuesta:**  
"En Phong evaluamos $\vec{R} \cdot \vec{V} = \cos(\theta)$, donde $\theta$ es el ángulo entre el vector de reflexión y la vista. En Blinn-Phong evaluamos $\vec{N} \cdot \vec{H} = \cos(\psi)$, donde $\vec{H} = \text{normalize}(\vec{L} + \vec{V})$ es el vector medio. Por trigonometría esférica, $\psi \approx \frac{\theta}{2}$. Dado que $\cos^s(\theta) \approx \cos^{4s}(\theta/2)$ para ángulos pequeños, el exponente de Blinn-Phong debe ser entre 2 y 4 veces mayor que el de Phong para producir un lóbulo especular visualmente idéntico. En nuestro shader aplicamos rigurosamente el factor $2\times$ sobre el exponente equivalente de rugosidad en `CalcSpecularFactor()` y mantenemos un mínimo de rugosidad perceptual de 0.05, evitando discontinuidades o exponentes infinitos."
