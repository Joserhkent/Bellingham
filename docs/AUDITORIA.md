# Auditoría técnica (22/11/2026)

Revisión completa del código contra `docs/ENUNCIADO_DOCX_EXTRAIDO.txt`. **No se modificó ningún archivo
producido en Blender** (los `.blend` solo se leyeron en modo `-b` para extraer datos): `assets/models/*.blend`, `tools/blender/*`, OBJ/GLB/MTL/texturas exportados,
avatares y los JSON de datos (`navigation_graph.json`, `rooms.json`, `doors.json`, `seats.json`,
`wall_colliders.json`, `validation.json`, `route_tests`). La aplicación solo los lee.

## 1. Problemas encontrados y corrección

### Pruebas que no probaban nada
- **Todas las pruebas con `assert()` se compilaban en Release con `NDEBUG`**: los `assert` desaparecían y
  las pruebas pasaban siempre. Ahora los ejecutables de prueba se compilan con `-UNDEBUG`.
- Varias pruebas imprimían "CORRECTO" sin comprobar el valor. Se sustituyeron por verificaciones reales.

### Navegación y simulación (sección 8)
- `NavGraph` era un grafo escrito a mano de 47 nodos que no coincidía con el edificio de Blender.
  Se reemplazó por `NavMesh`, que carga la malla horneada desde Blender (`navigation_graph.json`:
  34 202 celdas de 0.25 m, 61 049 aristas, 30 ambientes, 5 salidas) con A*, suavizado de ruta y
  replanificación cuando cambian los bloqueos.
- El simulador avanzaba con el `deltaTime` del render, así que los resultados dependían de los FPS.
  Ahora usa paso fijo de 0.02 s con acumulador e interpolación; la prueba compara 30 y 144 FPS.
- Velocidades irreales (2.6–3.2 m/s en los avatares). Ahora 1.34 ± 0.20 m/s (Weidmann) y 0.68 m/s
  para movilidad reducida; 0.62·v en escaleras.
- Agentes atascados en puertas (9/31 evacuados) por la suma de fuerzas de muro, y aceleraciones de
  56–94 m/s². Se corrigió la fuerza de muro (punto más cercano con erosión) y se limitó la
  aceleración a 6 m/s².
- No existían los 3 escenarios parametrizables. Ahora hay incendio (fuego que crece, humo que se
  propaga entre pisos y reduce velocidad y visibilidad, dosis que incapacita), sismo (sacudida,
  escalera bloqueada, escombros, corte de energía) y congestión (obstáculos móviles, salida cerrada,
  costo por densidad en A*). Todos los parámetros se editan en el Inspector y se guardan en JSON.
- Máquina de estados con `explorar`, `advertir`, `evacuar`, `auxiliar` y `esperar` (más órdenes:
  ir a, seguir, detenido, incapacitado, evacuado).
- El incendio por defecto empezaba en el laboratorio asignado a un integrante (Alex), que quedaba
  incapacitado en todas las demostraciones. Ahora empieza en un laboratorio sin integrantes asignados (LAB B).

### Voz (sección 9)
- `VoiceSystem` no hacía STT real. Se reemplazó por la cadena descrita en `docs/VOZ.md`: Whisper,
  IA con esquema JSON, validador, ejecutor, TTS cancelable, visemas y registro.
- El intérprete aceptaba órdenes peligrosas: "Pedro ve al laboratorio C" movía a Joserh. Ahora un
  nombre desconocido provoca una pregunta de aclaración.
- La sincronía labial cambiaba de visema con saltos. Ahora usa coarticulación continua; la prueba
  mide la pendiente máxima.

### Render (secciones 6-7)
- Linterna: el shader aplicaba `cos(radians())` a un valor que ya era un coseno, así que el cono
  salía mal. Ahora se pasan grados.
- El apagón oscurecía también las luces de emergencia. Ahora el apagón corta solo las luminarias de
  red; las de emergencia (a batería) y la linterna siguen encendidas, y las de emergencia se
  encienden solas durante una alarma sin energía.
- Faltaba la pérdida de visibilidad por humo. Ahora hay extinción de Beer-Lambert a lo largo del rayo
  de vista, con el mismo modelo de humo del simulador y limitada a la altura de cada piso.
- Corrección gamma sin linealizar las texturas sRGB. Ahora se linealiza el color base.
- El picking solo devolvía la entidad. Ahora reporta malla, índice de triángulo, baricéntricas,
  vértices y normal, con resaltado en pantalla y verificación de la reconstrucción en la prueba.
- El Inspector mostraba "ESTADO DEL MODELO: PROVISIONAL … cotas estimadas" y una tabla de cotas
  inventada que ya no correspondían al modelo de Blender. Se eliminaron.
- La matriz de modelo del Inspector ignoraba la jerarquía del grafo de escena. Ahora usa la matriz de mundo.

### Avatares, asientos y color (revisión del 22-23/11)
- **Sentarse**: el clip `sit` de los GLB rota muslos y canillas con el signo invertido (el rig se giró 180°
  al exportar) y las rodillas quedaban detrás del cuerpo; además conserva la pelvis a 0.92 m, así que el
  avatar flotaba. Se corrige al cargar el modelo (`Avatar::fixSitClip`) y al sentarse se baja la raíz con la
  pose real medida (`Avatar::sitMetrics`): cadera 9-13 cm sobre el asiento, suelas en el piso (±3.5 cm).
- **Orientación**: los GLB miran a -Z, que es la convención que ya usaba el código (verificado midiendo
  dedos de los pies y mandíbula con el skinning del motor, `tests/test_avatar_pose`).
- **Asientos**: `seats.json` usaba +0.38 m en X mundial y yaw fijo, e ignoraba los escritorios docentes.
  `tools/export_seats_v2.py` (solo lectura de `assets/models/Facultad_UNT.blend`) localiza la superficie por
  geometría y la orientación hacia el tablero con `matrix_world`: `assets/data/seats_v2.json`, 825 asientos
  (759 carpetas, 26 docentes, 40 posiciones en bancas). La app no ofrece asientos ocupados ni de otro piso.
- **Manos que atravesaban muros**: no faltaban colisionadores (se recorrió toda la malla de navegación: 0
  muros sin colisionador a la altura de la mano). Los dedos llegaban a 0.34-0.39 m del eje y la caja medía
  0.22 m. Se relajan los brazos de los clips de pie (manos a 0.26 m) y la caja del integrante controlado
  mide 0.36 m de semiancho (cabe por puertas de 0.9 m).
- **Piel oscura**: el shader linealizaba también los colores de material, que en glTF ya son lineales
  (0.37 → 0.11). Ahora solo se linealizan las texturas sRGB. Los `.blend` usan la transformada de vista
  **AgX**; la app ahora la reproduce (Inspector → Salida de color, exposición +1.3 EV por defecto; gamma 2.2
  sigue disponible para comparar).
- **Consola de voz** rediseñada según 9.2-9.5: selector del integrante, estado STT/IA/TTS/micrófono, tarjeta
  del último comando (texto, intención, parámetros, datos del motor, resultado, latencias), repetir/cancelar,
  pestañas de sincronía labial, registro, ajustes y privacidad; "Borrar todo" elimina audio y transcripciones.
- El contador de FPS promediaba las pausas de carga y de captura (mostraba 1 FPS); el valor real es ~33 FPS.
- Al devolver un integrante al simulador quedaba "detenido" para siempre; ahora retoma la evacuación si hay
  alarma o vuelve a reposo.

### Multitud, órdenes compuestas y prueba final (revisión del 23/11)
- **La multitud eran cápsulas de colores.** Ahora son personas: `tools/crowd/make_crowd_lods.py` (Blender headless,
  lee los GLB del equipo sin modificarlos) genera `assets/avatars/crowd/crowd_<integrante>_{0,1}.glb`, versiones de
  unos 4.5 k triángulos con el mismo esqueleto y clips y con ropa y cabello de otros colores. `sim/CrowdRenderer`
  agrupa a los agentes por variante y fase del paso, así que las matrices de huesos se suben una vez por grupo.
  El estado de emergencia se ve en un disco a los pies; los incapacitados aparecen tendidos.
- **Las órdenes compuestas de la sección 9.4 no funcionaba ninguna**, y tampoco el ejemplo de la prueba final.
  Ahora las 6 se descomponen y se ejecutan completas (`tests/test_compound_commands`):
  - Nueva acción de operador `simular_emergencia`: un incendio o sismo en cualquier ambiente, salida o escalera.
  - Consultas calculadas por el motor:
    - `riesgo`: puntuación por persona según humo, distancia al fuego, distancia a la salida, movilidad y dosis acumulada.
    - `sin_ruta`: un Dijkstra desde todas las salidas sobre la malla con los bloqueos actuales.
    - `visibilidad`: la luminancia del render combinada con la fórmula de Jin, V = K/σ.
    - `verificar_salida` y `explicar`: los términos reales del costo de A*.
  - Referencias resueltas con el estado del motor: «el laboratorio» (el más cercano), «el avatar más alejado de la
    salida», «tu posición», «las personas en mayor riesgo».
  - «Cancela la orden anterior» anula la orden de movimiento del integrante y dice cuál era.
  - Una comparación se calcula desde el destino de la orden anterior.
  - El intérprete local separa las cláusulas por la puntuación. «Principales» ya no se confunde con un nombre,
    mientras que «Pedro» sigue rechazándose.
- **Prueba final («activar una emergencia en una ubicación no anunciada», «modificar al menos un obstáculo»).**
  En el panel, «Prueba final» → «Incendio aquí», «Sismo aquí», «Obstáculo», «Mover obstáculo» y «Quitar
  obstáculos»; se hace clic sobre el piso. La malla se bloquea al instante y todos replanifican. Lo mismo se
  puede pedir por voz: «Simula un incendio en el laboratorio A».
- Guiones de grabación por integrante (`docs/GUIONES_VOZ.md`, `docs/guiones/<nombre>.md`). *Rediseñados el 27/11:*
  todos graban 30 frases (diseño cruzado), más 6 consignas libres, 5 frases con ruido real y 5 órdenes en vivo.

### Aplicación
- Al pulsar R se salía del manejador de teclado antes de tiempo; teletransportar a un piso llevaba a
  (0, y, 0), fuera del edificio, y la cámara seguía al avatar; L encendía la linterna y además rotaba
  la selección; el balanceo de cabeza desplazaba la posición física; la vista cenital no estaba
  centrada en el edificio; las etiquetas usaban coordenadas del framebuffer (mal en HiDPI); había
  código de asientos duplicado; la ruta se recalculaba en cada fotograma. Todo esto está corregido.
- Las puertas se abren solas al paso de los agentes y pueden bloquearse por voz.
- La gravedad era de 14 m/s². Ahora es 9.81 m/s², con un salto de 0.46 m.
- Se cerraba la aplicación con *segfault*: un buffer GL estático se destruía después del contexto.

## 2. Resultados medidos

- `ctest`: **14/14 pruebas pasan** (con los `assert` activos), incluidas `test_avatar_pose` y `test_compound_commands`.
- Evacuación (`run_experiments 3 60`; 65 agentes, 3 semillas):

| Escenario | Tiempo total medio | Desv. | Evacuados | Observación |
|---|---|---|---|---|
| Incendio | 149.2 s | 5.7 s | 62–65 / 65 | 0–1 incapacitados por humo |
| Sismo | 160.2 s | 5.0 s | 57–60 / 65 | 1–5 agentes sin ruta (encerrados por escombros) |
| Congestión | 123.7 s | 6.2 s | 64–65 / 65 | en una semilla 1 agente no llega a salir |

- Rendimiento: unos 30 FPS en una AMD Radeon integrada (Renoir) con el edificio completo (980 k
  triángulos), sombras 2048², vista cenital y 65 agentes. La simulación consume unos 2 ms por fotograma.
- Voz, texto: 100 % sobre el corpus propio (**sobreajustado**, ver `docs/VOZ.md`).
- Voz, audio (`voice_eval`, Whisper small q5_1, **solo voces sintéticas espeak**; 49 frases × 3 voces × 4 condiciones):

| Condición | Precisión de intención | Rechazo correcto | STT medio |
|---|---|---|---|
| limpio | 57-59 % | 90-100 % | 0.7-1.4 s |
| ruido blanco 20 dB | 49-63 % | 70 % | 0.8-1.2 s |
| murmullo 10 dB | 49-59 % | 80-90 % | 0.7-0.8 s |
| murmullo 5 dB | 33-43 % | 80-90 % | 0.9 s |

  La mayoría de los errores terminan en `desconocido` (la orden se rechaza y se pide repetir), no en una acción
  equivocada. La voz robótica de espeak es mucho peor para Whisper que una voz humana: estas cifras son una cota
  inferior y **no sustituyen** la prueba con 3 hablantes reales. Matriz de confusión en `results/voice_eval_confusion.txt`.

## 3. Lo que falta y depende del equipo

1. **Grabar las voces reales.** Cada integrante sigue su guion de `docs/guiones/<nombre>.md` (bloques A–D, unos
   15 minutos). El formato es WAV 16 kHz mono 16 bits en `data/voz/<nombre>/`
   (`tools/voz/convertir.sh` convierte desde el celular). Luego se ejecuta `voice_eval`. Sin eso, la métrica del requisito 9.5 solo está cubierta con voces sintéticas.
2. Probar la consola en vivo con micrófono y medir la latencia fin-de-habla→acción en el registro CSV.
3. Exportar `ANTHROPIC_API_KEY` para evaluar el intérprete con IA; sin clave se usa el intérprete local.
4. En el sismo, algunos agentes quedan encerrados por los escombros. Es el comportamiento esperado
   del modelo (esperan rescate), pero conviene explicarlo en la sustentación.

## 4. Reproducir

```bash
git submodule update --init --recursive
tools/descargar_modelos.sh                 # modelos Whisper (~240 MB, no versionados)
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j
(cd build && ctest)
./build/run_experiments 5 60               # results/experimentos/resumen.csv
./build/voice_eval                         # results/voice_eval_audio.json
./build/grafiK --capture results/capturas  # recorrido automático con capturas
GRAFIK_PROFILE=1 ./build/grafiK            # tiempos por pase de render
```
