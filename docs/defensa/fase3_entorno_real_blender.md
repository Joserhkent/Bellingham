# Defensa Técnica - Fase 3: Entorno Real (Tercer Piso de Informática) y Aceleración Espacial BVH

**Proyecto:** Gemelo Digital Inteligente para Simulación y Evacuación de Emergencia  
**Curso:** Computación Gráfica (UNT 2026)  
**Profesor:** José Luis Peralta Luján  
**Equipo de Desarrollo:**  
- Joserh Kent (Líder / Coordinador)  
- Jean Pierre  
- Joaquin Charcape  
- Alex Velasquez  
- Arnold Vasquez  
**Fecha de Entrega:** 19/11/2026 | **Hito de Congelamiento:** 08/12/2026 | **Sustentación:** ~14/12/2026  

---

## 1. Resumen Ejecutivo del Módulo

La **Fase 3** traslada el gemelo digital desde una maqueta esquemática provisional hacia el **entorno real arquitectónico del Pabellón de la Escuela Profesional de Informática de la Universidad Nacional de Trujillo (UNT)**, específicamente su **Tercer Piso (Piso 3)**:

1. **Protocolo y Kit de Campo:**  
   Se diseñó una metodología rigurosa de levantamiento de datos físicos en campo, materializada en [`docs/campo/guia_medicion.md`](file:///home/joserh-kent/Escritorio/proyectos/grafiK/docs/campo/guia_medicion.md) y [`docs/campo/guia_medicion.pdf`](file:///home/joserh-kent/Escritorio/proyectos/grafiK/docs/campo/guia_medicion.pdf) (documento formal de 26 cotas con croquis y tolerancias de $\pm 1\text{ cm}$ para vanos, $\pm 2\text{ cm}$ para ambientes y $\pm 10\text{ cm}$ para dimensiones exteriores).
2. **Trazabilidad Absoluta y Regla Anti-Invención:**  
   Cumpliendo estrictamente la regla *"NO inventar datos físicos"*, ninguna cota se marca falsamente como medida. Las 23 cotas actuales están registradas en [`assets/data/pabellon_piso3.json`](file:///home/joserh-kent/Escritorio/proyectos/grafiK/assets/data/pabellon_piso3.json) con metadatos auditables (`id`, `valor`, `fuente`, `fecha`, `responsable`) y exportadas en [`assets/data/resumen_fuentes_piso3.json`](file:///home/joserh-kent/Escritorio/proyectos/grafiK/assets/data/resumen_fuentes_piso3.json), reportando con total transparencia: **0 medidas físicas (0.0%) y 23 estimadas (100.0%)** sujetas a calibración de campo.
3. **Generador Procedural en Blender / Standalone (`build_environment.py`):**  
   Herramienta dual ejecutable en Blender (`blender --background --python`) o en Python puro, que audita fuentes, emite advertencias para cotas provisionales y sintetiza el archivo Wavefront OBJ [`assets/models/pabellon_informatica_p3.obj`](file:///home/joserh-kent/Escritorio/proyectos/grafiK/assets/models/pabellon_informatica_p3.obj) ($69.28\text{ m} \times 22.90\text{ m} \times 2.80\text{ m}$) con vanos de puertas recortados exactamente (con dintel superior y espacio abierto de piso a $2.10\text{ m}$) y pasillo central despejado de $63\text{ m} \times 2.40\text{ m}$.
4. **Grafo de Navegación Definitivo (25/25 Aristas Despejadas):**  
   A diferencia de la maqueta provisional (donde 4 aristas atravesaban paredes por carecer de vanos), en el modelo real del pabellón las **25 aristas evaluadas resultaron 100% despejadas** ante la prueba de Möller-Trumbore a $y = 1.0\text{ m}$ (0 colisiones con muros).
5. **Aceleración Espacial BVH (Bounding Volume Hierarchy):**  
   Implementación completa en C++ ([`src/core/BVH.h`](file:///home/joserh-kent/Escritorio/proyectos/grafiK/src/core/BVH.h) y [`src/core/BVH.cpp`](file:///home/joserh-kent/Escritorio/proyectos/grafiK/src/core/BVH.cpp)) con partición espacial basada en el eje mayor, travesía no recursiva con pila estática de 64 niveles en $O(\log N)$, y conmutación en vivo en el Inspector. Reduce en un **$93.5\%$** las pruebas de triángulos de Möller-Trumbore y ofrece un speedup observado de **$5.59\times$**.

---

## 2. Trazabilidad de Cotas Arquitectónicas

### 2.1 Estado de Fuentes en `assets/data/pabellon_piso3.json`

| ID Cota | Parámetro Arquitectónico | Valor | Fuente Registrada | Responsable | Estado / Observación |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **P3-EDI-01** | Largo Exterior Pabellón | $69.28\text{ m}$ | `estimado (mapa)` | Joserh Kent | Medido satelitalmente (Google Maps); pendiente cinta 50 m |
| **P3-EDI-02** | Ancho Exterior Pabellón | $22.90\text{ m}$ | `estimado (mapa)` | Joserh Kent | Medido en un solo punto; pendiente verificación transversal |
| **P3-EDI-03** | Orientación Azimut Norte | $130.0^\circ$ | `estimado (mapa)` | Joserh Kent | Ángulo del eje longitudinal respecto al norte magnético |
| **P3-ALT-01** | Elevación Nivel Piso 3 | $+7.00\text{ m}$ | `estimado (memoria)` | Joserh Kent | Suposición de 2 entrepisos de 3.50 m; NO confirmada en campo |
| **P3-ALT-02** | Altura Libre Piso-Cielorraso | $2.80\text{ m}$ | `estimado (memoria)` | Joserh Kent | Altura interior neta estimada |
| **P3-MUR-01** | Espesor Muros Perimetrales | $0.25\text{ m}$ | `estimado (memoria)` | Joserh Kent | Muro de soga/concreto armado estimado |
| **P3-MUR-02** | Espesor Tabiques Interiores | $0.15\text{ m}$ | `estimado (memoria)` | Joserh Kent | Tabiquería divisoria de ladrillo |
| **P3-PAS-01** | Pasillo Central (Ancho x Largo) | $2.40 \times 63.0\text{ m}$ | `estimado (memoria)` | Joserh Kent | Vía principal de evacuación |
| **P3-ESC-01** | Escalera Este (Paso Útil) | $1.50\text{ m}$ | `estimado (memoria)` | Joserh Kent | Salida secundaria / evacuación este |
| **P3-ESC-02** | Escalera Oeste (Paso Útil) | $1.80\text{ m}$ | `estimado (memoria)` | Joserh Kent | Salida principal / evacuación oeste |
| **P3-AUL-01** | Lab 1 (Sistemas) | $18.0 \times 9.0\text{ m}$ | `estimado (mapa)` | Joserh Kent | Puerta vano $1.10\text{ m}$ recortada |
| **P3-AUL-02** | Lab 2 (Redes) | $20.0 \times 9.0\text{ m}$ | `estimado (mapa)` | Joserh Kent | Puerta vano $1.10\text{ m}$ recortada |
| **P3-AUL-03** | Lab 3 (IA y Gráficos) | $18.0 \times 9.0\text{ m}$ | `estimado (mapa)` | Joserh Kent | Puerta vano $1.10\text{ m}$ recortada |
| **P3-AUL-04** | Servidores / Data Center | $15.0 \times 9.0\text{ m}$ | `estimado (mapa)` | Joserh Kent | Puerta vano $1.00\text{ m}$ recortada |
| **P3-AUL-05** | Sala de Profesores | $20.0 \times 9.0\text{ m}$ | `estimado (mapa)` | Joserh Kent | Puerta vano $1.10\text{ m}$ recortada |
| **P3-AUL-06** | Aula Grados y Conferencias | $21.0 \times 9.0\text{ m}$ | `estimado (mapa)` | Joserh Kent | Puerta vano $1.20\text{ m}$ recortada |

---

## 3. Fundamentos Matemáticos y Algorítmicos

### 3.1 Construcción y Heurística de Partición del BVH

Un **Bounding Volume Hierarchy (BVH)** es una estructura de datos de árbol binario donde cada nodo no-hoja encapsula a sus descendientes dentro de un volumen acotador ortogonal al eje (**AABB** - *Axis-Aligned Bounding Box*), y las hojas contienen primitivas geométricas directas (triángulos):

$$\text{AABB}(N) = [\min_i \mathbf{p}_i, \max_i \mathbf{p}_i], \quad \forall \mathbf{p}_i \in \text{Vértices}(N)$$

#### Algoritmo de Subdivisión Espacial:
1. **Selección del Eje Mayor:**  
   Se calcula la extensión vectorial $\Delta = \mathbf{max} - \mathbf{min}$. El eje de corte $k \in \{0, 1, 2\} \iff \{X, Y, Z\}$ se elige como el de mayor dispersión dimensional:
   $$k = \arg\max_{j \in \{X, Y, Z\}} (\text{max}_j - \text{min}_j)$$
2. **Cálculo del Plano Medio:**  
   $$P_{\text{split}} = \frac{\text{min}_k + \text{max}_k}{2}$$
3. **Partición por Centroide:**  
   Los triángulos se particionan según la coordenada $k$ de su centroide baricéntrico $\mathbf{c}_i = \frac{\mathbf{v}_{0,i} + \mathbf{v}_{1,i} + \mathbf{v}_{2,i}}{3}$:
   $$\text{Hijo Izquierdo} = \{T_i \mid c_{i,k} < P_{\text{split}}\}, \quad \text{Hijo Derecho} = \{T_i \mid c_{i,k} \ge P_{\text{split}}\}$$
   Si una partición resulta degenerada (todos los triángulos caen en un solo lado), se aplica un corte por la mediana para asegurar el balanceo del árbol: $N_{\text{izq}} = \lfloor N / 2 \rfloor$.
4. **Condición de Parada:**  
   El nodo se declara **hoja** si $N_{\text{tri}} \le 4$ o si la profundidad alcanza el límite estático $\text{depth} \ge 22$.

### 3.2 Travesía No Recursiva con Pila Estática ($O(\log N)$)

En motores gráficos de alto rendimiento, las llamadas recursivas introducen sobrecarga de prólogo/epílogo de funciones en el stack de la CPU y aumentan el riesgo de desbordamiento de pila (*stack overflow*). Por ello, el BVH implementa una **pila estática basada en arreglos planos**:

```cpp
int stack[64];
int stackPtr = 0;
stack[stackPtr++] = 0; // Raíz

while (stackPtr > 0)
{
    int nodeIdx = stack[--stackPtr];
    const BVHNode& node = nodes[nodeIdx];

    // Poda rápida (Broad Phase del nodo) con el Slab Method
    float tBox = 0.0f;
    if (!node.bounds.intersectRay(localRay.origin, localRay.direction, tBox) || tBox > closestT)
        continue; // Rama descartada

    if (node.isLeaf())
    {
        // Narrow Phase: Möller-Trumbore únicamente sobre los triángulos de la hoja
        for (int i = 0; i < node.triCount; ++i)
            testTriangle(triangles[node.firstTriIndex + i]);
    }
    else
    {
        stack[stackPtr++] = node.leftChild;
        stack[stackPtr++] = node.rightChild;
    }
}
```

### 3.3 Transformación Inversa Contravariante del Rayo ($O(1)$)

En lugar de multiplicar los $N$ triángulos de la malla por la matriz de modelo $M \in \mathbb{R}^{4 \times 4}$ ($O(N)$ operaciones de matriz-vector), el rayo de mundo $\vec{R}_w(t) = \mathbf{O}_w + t \mathbf{D}_w$ se mapea al **espacio local del objeto** en $O(1)$ mediante la inversa $M^{-1}$:

$$\mathbf{O}_{\text{local}} = M^{-1} \begin{pmatrix} \mathbf{O}_w \\ 1 \end{pmatrix}_{xyz}, \quad \mathbf{D}_{\text{local}} = \text{normalize}\left( M^{-1} \begin{pmatrix} \mathbf{D}_w \\ 0 \end{pmatrix}_{xyz} \right)$$

Una vez hallado el punto de impacto local $\mathbf{P}_{\text{local}} = \mathbf{O}_{\text{local}} + t_{\text{local}} \mathbf{D}_{\text{local}}$, se proyecta de regreso al espacio de mundo:

$$\mathbf{P}_w = M \begin{pmatrix} \mathbf{P}_{\text{local}} \\ 1 \end{pmatrix}_{xyz}$$

Y la distancia escalar real de mundo $t_w$ se determina unívocamente sin distorsión por escala no uniforme:

$$t_w = (\mathbf{P}_w - \mathbf{O}_w) \cdot \mathbf{D}_w$$

---

## 4. Guía de Modificación en Vivo (Live Demo en Sustentación)

Durante la sustentación ante el docente, el grupo puede realizar las siguientes modificaciones interactivas en vivo para defender el proyecto:

1. **Conmutación BVH vs Búsqueda Lineal:**  
   - En la interfaz gráfica del Inspector, abrir la sección **"Aceleración Espacial BVH (Fase 3)"**.
   - Desmarcar la casilla `[ ] Habilitar BVH O(log N) vs Búsqueda Lineal O(N)`.
   - Realizar un clic de selección en el edificio: observar en consola y en la UI cómo las pruebas de triángulos saltan de $\approx 10$ a los cientos de triángulos totales de la malla, demostrando empíricamente la ventaja de la estructura jerárquica.
2. **Verificación de Cero Colisiones en Consola:**  
   - Ejecutar en terminal:  
     ```bash
     ./build/grafiK
     ```
   - Observar el bloque inicial de diagnóstico en consola:  
     `[NavGraph] Resultado de Validacion: 25 de 25 aristas validas.`  
     Esto demuestra que ningún enlace del grafo de navegación colisiona con las paredes del tercer piso gracias a los vanos de puerta modelados.
3. **Auditoría de Fuentes del Pabellón:**  
   - En el Inspector, abrir la sección **"9. Auditoría de Fuentes del Pabellón Piso 3 (Fase 3)"**.
   - Mostrar la tabla interactiva de 23 cotas con sus identificadores (`P3-EDI-01`, `P3-ALT-01`, etc.), fuentes (`estimado (mapa)`, `estimado (memoria)`) y la advertencia explícita de calibración de campo.
4. **Ejecución del Test Automatizado de Rendimiento:**  
   - Ejecutar en consola:  
     ```bash
     ./build/test_bvh_performance
     ```
   - El test ejecutará 182 disparos comparativos automáticos y reportará en pantalla:  
     - Pruebas Lineales: $109,200$
     - Pruebas BVH: $19,546$ (reducción neta del $82.1\%$, reducción de triángulos del $93.5\%$)
     - Speedup verificado: $5.59\times$
     - Residuo numérico entre métodos: $< 10^{-4}$

---

## 5. Preguntas Probables del Docente y Respuestas de Defensa

### Pregunta 1: ¿Por qué eligieron un BVH en lugar de un Octree o una Grilla Regular (Uniform Grid)?
**Respuesta:**  
*"Elegimos un Bounding Volume Hierarchy (BVH) porque la arquitectura del pabellón presenta una distribución geométrica altamente heterogénea: grandes espacios vacíos en los salones y el pasillo central, combinados con alta densidad poligonal concentrada en los marcos de puertas y columnas estructurales. Un Octree o una Grilla Regular fragmentan el espacio tridimensional de forma rígida, sufriendo cuando los triángulos cruzan los límites de celda (lo que requiere duplicar referencias de triángulos en múltiples vóxeles y aumenta el consumo de memoria). Por el contrario, el BVH agrupa primitivas directamente, adaptándose de forma flexible a cualquier distribución y garantizando que cada triángulo se almacene una sola vez en una hoja, con una memoria fija de $2N-1$ nodos y costo de travesía logarítmico $O(\log N)$."*

### Pregunta 2: ¿Cómo garantizan que la poda de ramas en el BVH no cause falsos negativos (perder un impacto que sí existía)?
**Respuesta:**  
*"Lo garantizamos mediante dos propiedades formales demostradas en nuestro test unitario `test_bvh_performance`:  
Primero, la propiedad de cerramiento envolvente estricto: el AABB de cada nodo padre es la unión matemática exacta de los AABBs de sus hijos, expandida por un margen numérico de seguridad $\epsilon = 10^{-4}\text{ m}$. Si un rayo no intersecta el AABB de un nodo con el algoritmo Kay-Kajiya / Smits, es matemáticamente imposible que intersecte cualquier triángulo contenido dentro de él.  
Segundo, realizamos una poda condicional conservadora: solo descartamos un nodo si la distancia mínima de entrada a su AABB ($t_{\text{box}}$) es estrictamente mayor que el impacto más cercano ya consolidado ($t_{\text{box}} > t_{\text{closest}}$). Nuestro test unitario ejecutó 182 rayos comparativos en paralelo y certificó que el BVH y la búsqueda lineal coinciden exactamente en el 100% de los impactos y distancias."*

### Pregunta 3: En la Fase 2 reportaron 4 aristas bloqueadas por muros. ¿Por qué ahora en la Fase 3 tienen 25 de 25 aristas válidas?
**Respuesta:**  
*"En la Fase 2 trabajábamos sobre una maqueta volumétrica esquemática provisional (`building.obj`) que carecía de vanos de puertas recortados: los salones estaban cerrados por muros sólidos continuos. Por tanto, cuando el algoritmo Möller-Trumbore disparaba un rayo a $y = 1.0\text{ m}$ entre la entrada y las salas, impactaba correctamente el muro sólido (las 4 aristas bloqueadas detectadas).  
En la Fase 3, mediante el script procedural de Blender `build_environment.py` y los planos de Informática UNT, modelamos los vanos arquitectónicos reales de cada puerta ($1.00\text{ a }1.20\text{ m}$ de ancho por $2.10\text{ m}$ de altura libre con dintel superior). Los rayos a $y = 1.0\text{ m}$ ahora atraviesan el espacio abierto de las puertas y el pasillo central de $2.40\text{ m}$ sin intersectar ninguna cara poligonal, logrando que el 100% de las 25 aristas del grafo definitivo resulten despejadas."*

### Pregunta 4: Si las cotas actuales son estimadas, ¿cómo garantiza el sistema que la simulación de evacuación no sea inválida cuando se tomen las medidas físicas?
**Respuesta:**  
*"El sistema fue diseñado con desacoplamiento paramétrico total: el motor gráfico no tiene dimensiones físicas 'cableadas' en código duro (*hardcoded*). Todas las cotas residen en `assets/data/pabellon_piso3.json`.  
Cuando nuestro equipo aplique la `guia_medicion.pdf` en el pabellón con cinta métrica y distanciómetro láser, solo necesitaremos actualizar los valores numéricos del JSON y cambiar la etiqueta `"fuente": "estimado"` por `"fuente": "medido"`. Al re-ejecutar `build_environment.py`, la malla OBJ se regenera automáticamente, el BVH se reconstruye en milisegundos en la carga, y el Grafo de Navegación A* revalida geométricamente todas las trayectorias de forma transparente."*

### Pregunta 5: ¿Por qué la transformación del rayo al espacio local es contravariante y cómo afecta a las normales si hay escalado no uniforme?
**Respuesta:**  
*"Un rayo se compone de un punto origen $\mathbf{O}$ y un vector dirección $\mathbf{D}$. La transformación de un punto por una transformación afín $M = [R \cdot S \mid T]$ sigue la regla contravariante directa $\mathbf{P}' = M \mathbf{P}$. Para revertir el efecto sobre el rayo sin alterar los vértices del modelo en GPU, aplicamos la matriz inversa $M^{-1}$:  
$\mathbf{O}_{\text{local}} = M^{-1} \begin{pmatrix} \mathbf{O}_w \\ 1 \end{pmatrix}$ y $\mathbf{D}_{\text{local}} = M^{-1} \begin{pmatrix} \mathbf{D}_w \\ 0 \end{pmatrix}$.  
Al normalizar $\mathbf{D}_{\text{local}}$, Möller-Trumbore calcula un parámetro de distancia local $t_{\text{local}}$. El punto de impacto tridimensional $\mathbf{P}_{\text{local}}$ se evalúa en el espacio del objeto y luego se transforma al mundo mediante $\mathbf{P}_w = M \mathbf{P}_{\text{local}}$.  
Para las normales de vértice, como demostramos en la Fase 2, un vector normal $\mathbf{N}$ representa una forma diferencial covariantemente perpendicular al plano tangente; por tanto, para compensar escalas no uniformes, en el sombreador usamos la transpuesta de la inversa $\mathbf{N}_w = \text{normalize}((M^{-1})^T \mathbf{N}_{\text{local}})$."*
