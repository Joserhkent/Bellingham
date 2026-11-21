# Facultad UNT · Reconstrucción arquitectónica 3D

Modelo elaborado el 20 de noviembre de 2026 a partir de las 51 fotografías proporcionadas y las especificaciones del encargo. Escena activa: `UNT_FACULTAD`.

**Es una reconstrucción conceptual basada en fotografías, no un levantamiento métrico.** La envolvente nominal es de 86 × 22 m, los niveles están a Z = 0, 4 y 8 m y la cubierta a 12 m. Los ambientes interiores, elementos no fotografiados, longitud del puente y escalera posterior se estimaron. Veredas, marquesinas y elementos de fachada sobresalen de la envolvente nominal.

## Archivos

| Archivo | Uso |
|---|---|
| `Facultad_UNT.blend` | Modelo editable, materiales y texturas empacados, diez colecciones solicitadas y cámaras. |
| `Facultad_UNT.glb` | Edificio, puertas, vidrios, muebles y marcadores. glTF 2.0 sin dependencias externas ni extensiones obligatorias. |
| `Facultad_UNT_NAV.glb` | Superficies transitables separadas; no se dibujan como parte del edificio. |
| `navigation_graph.json` | Grafo bidireccional listo para A* / Dijkstra; aristas de escaleras y puertas identificadas. |
| `rooms.json`, `doors.json` | Ambientes con coordenadas y puertas con posición mundial de bisagra. |
| `validation.json`, `navigation_validation.json`, `route_tests.json`, `gltf_validation.json` | Resultados de las comprobaciones ejecutadas. |
| `01_Exterior.png`, `02_Pasillo_Informatica.png`, `03_Lab_C.png` | Vistas renderizadas del modelo. |
| `04_Planta_P3.png` | Plano esquemático de la distribución adoptada. |
| `run_project.py` | Reconstruye y exporta el proyecto en un archivo Blender nuevo; usa los demás scripts y `textures/`. |
| `navigation_demo.py` | Ejemplo ejecutable de A* y Dijkstra, sin paquetes externos. |

## Revisión en Blender

Abre `Facultad_UNT.blend`. La escena inicial del usuario se conserva en una escena aparte. La escena activa contiene el modelo completo. La colección `10_NAVMESH_TRANSITABLE` está desactivada en el visor y oculta en el render; puedes activarla en el Outliner para inspeccionarla en alambre. `00_PRESENTACION` contiene solamente contexto, luces y cámaras de presentación.

Las cámaras disponibles son exterior general, fachada, pasillo del piso 3, Lab C, Info 5, escalera y planta superior. Selecciona la cámara deseada, conviértela en cámara activa y usa el teclado numérico 0 para verla. Los objetos incluyen propiedades `floor` y `semantic` para facilitar el filtrado.

Las puertas tienen su origen en la bisagra y están abiertas. Se pueden rotar localmente alrededor de Z en Blender. Los vidrios de las hojas son hijos de las puertas y acompañan su movimiento. Se mantienen las mallas compartidas del mobiliario, puertas y ventanas.

## Coordenadas y distribución

Una unidad de Blender equivale a un metro. X crece desde la fachada hacia el fondo; Y crece desde el lateral derecho hacia el izquierdo; Z es vertical. Las cotas indicadas son las del modelo, no mediciones individuales de cada habitación.

| Elemento | X (m) | Y (m) | Z de piso (m) |
|---|---:|---:|---:|
| Pasillo central | 0–86 | 9,25–12,75 | 0 / 4 / 8 |
| Escalera principal | 2–9,2 | 14–18,6 | 0 / 4 / 8 |
| Escalera posterior | 76–83,2 | 14–18,6 | 0 / 4 / 8 |
| Puente aéreo | 41–45 | −14–0 | 4 |
| Terraza frontal izquierda | 0–12 | 9,25–22 | 8 |
| Hall transversal de Física | 40–46 | 0–22 | 0 / 4 |

Piso 3, avanzando hacia +X:

| Lado | Ambiente | X (m) | Y (m) |
|---|---|---:|---:|
| Izquierdo | Galería, placas y banca | 12–16 | Borde del pasillo |
| Izquierdo | Lab C | 16–29 | 13–21,75 |
| Izquierdo | Departamento Académico | 29–35 | 13–21,75 |
| Izquierdo | Sala de Profesores | 35–43 | 13–21,75 |
| Izquierdo | Lab A | 43–58 | 13–21,75 |
| Izquierdo | Lab B modular, estimado | 58–74 | 13–21,75 |
| Derecho | Dirección, secretaría y áreas de apoyo | 12–31 | 0,25–9 |
| Derecho | Info 2, frente a Sala de Profesores | 31–43 | 0,25–9 |
| Derecho | Info 3 | 43–57 | 0,25–9 |
| Derecho | Aula Info 5 | 57–73 | 0,25–9 |
| Derecho | Aula Info 6 modular, estimada | 73–86 | 0,25–9 |

Los pisos 1 y 2 son modulares. Lab D Electrónica se ubica junto al hall central del piso 1. Las escaleras cuentan con 24 contrahuellas por desnivel de 4 m: dos tramos de 12, contrahuella de 0,1667 m y huella de 0,30 m. Se dejaron huecos reales en las losas.

## Integración con C++ / OpenGL / Assimp

El GLB usa glTF 2.0 estándar: materiales metallic-roughness, imágenes PNG embebidas, índices triangulados y mallas compartidas. No requiere Draco, Meshopt ni extensiones de instanciado. La reutilización de mallas debe aprovecharse en el motor mediante los índices de mesh y las transformaciones de cada nodo.

El exportador usa **Y-up de glTF**. Los JSON auxiliares conservan **Z-up de Blender**. La conversión de puntos es:

```text
(x, y, z) de Blender → (x, z, −y) en glTF
```

Las bisagras locales pasan de Z en Blender a Y en glTF. Conserva la jerarquía y las matrices de los nodos; `aiProcess_PreTransformVertices` puede destruir la organización necesaria para mover las hojas de puerta. Los marcadores son nodos vacíos llamados `LIGHT_MAIN_*`, `LIGHT_EMERG_*`, `HAZARD_FIRE_*` y `EXIT_*`; no son luces físicas activas del motor. Los anclajes de incendio tienen `active=false`.

El material de vidrio usa alpha BLEND. El motor necesita su propio pase de transparencias y ordenación adecuados. Las luces de presentación y el suelo de contexto no están en el GLB del edificio.

## Navegación y pruebas

La malla de navegación excluye muros y volúmenes de muebles, usa celdas de 0,25 m y un radio de agente de 0,20 m. Las escaleras se representan como rampas conectadas mediante descansos. El grafo constituye la referencia de conectividad entre las superficies separadas y evita depender de soldar bordes con distinta subdivisión.

El grafo contiene 34 202 nodos y 61 049 aristas. Los 30 ambientes tienen ruta a una salida de planta baja tanto con las dos escaleras disponibles como bloqueando cualquiera de ellas por separado. A* y Dijkstra dieron el mismo coste en la prueba de Info 5 a la salida frontal. Se identificaron cinco terminales: frontal, posterior, dos salidas del hall y puente del piso 2. **El extremo del puente conduce a un destino no modelado; las pruebas de salida a nivel de suelo no lo contabilizan como destino final.**

```bash
python3 navigation_demo.py --validate
python3 navigation_demo.py --room P3_AULA_INFO_5 --exit EXIT_P1_PRINCIPAL
python3 navigation_demo.py --room P3_AULA_INFO_5 --exit EXIT_P1_PRINCIPAL --block stairs_principal
python3 verify_glb.py
```

Las aristas son `[origen, destino, distancia_m, tipo, identificador_puerta_opcional]` y se recorren en ambos sentidos. `rooms` y `exits` contienen puntos de acceso iniciales. Para puertas de ambiente, filtra las aristas por identificador `DOOR_P*_...`; los cambios en portones exteriores, la mampara frontal o la geometría requieren actualizar sus obstáculos y recalcular el grafo. No hay simulación de humo, capacidad de evacuación, interacción de agentes o normativa implementada en estos archivos.

La comprobación geométrica no encontró escalas distintas de 1, caras degeneradas, volúmenes cerrados invertidos, mobiliario flotante ni intersecciones de cajas de mobiliario con muros superiores a 25 mm. Esas comprobaciones no equivalen a certificar toda intersección entre todas las mallas ni a validar una ruta de evacuación real. El modelo necesita medición y revisión en campo antes de ese uso.

## Correspondencia de fotos

Se encontraron las 51 fotografías en la carpeta indicada. Los archivos `image_a0403b.jpg`, etc., no figuraban con esos nombres, pero las tomas equivalentes se identificaron visualmente:

| Grupo del índice | Archivos observados |
|---|---|
| Fachada y volumetría | `3.41.09 PM.jpeg`, `3.41.09 PM (1).jpeg`, `3.41.09 PM (2).jpeg`, `3.41.10 PM.jpeg`, `3.41.10 PM (1).jpeg`, `3.41.10 PM (2).jpeg` |
| Hall central y Lab D | `3.46.09 PM.jpeg`, `3.46.09 PM (1).jpeg`, `3.46.09 PM (2).jpeg`, `3.46.10 PM.jpeg`, `3.46.13 PM.jpeg` |
| Escaleras, terraza, oficinas, Lab C y aula | Fotografías con los nombres y horarios citados en el encargo |

Los nombres anteriores omiten el prefijo común `WhatsApp Image 2026-11-20 at `. Las fotos no se incluyen duplicadas en el paquete.
