# Guiones de voz por integrante

Archivo generado por `tools/voz/generar_guiones.py` a partir de `tests/data/voice_corpus.json`.

## Quién graba qué

Cada frase la graban **3 integrantes distintos** (el enunciado pide al menos tres hablantes). Cada integrante tiene su guion, con solo sus frases:

- [Joserh Kent](guiones/joserh.md): 33 frases → carpeta `data/voz/joserh/`
- [Jean Pierre](guiones/jean.md): 33 frases → carpeta `data/voz/jean/`
- [Joaquin Charcape](guiones/joaquin.md): 33 frases → carpeta `data/voz/joaquin/`
- [Alex Velasquez](guiones/alex.md): 33 frases → carpeta `data/voz/alex/`
- [Arnold Vasquez](guiones/arnold.md): 33 frases → carpeta `data/voz/arnold/`

| N.º | Frase | La graban |
|---|---|---|
| 0 | Joserh ve al laboratorio C | Joserh, Jean, Joaquin |
| 1 | Jean, dirigete a la sala de profesores | Jean, Joaquin, Alex |
| 2 | Alex camina hasta la direccion de escuela | Joaquin, Alex, Arnold |
| 3 | Arnold anda al laboratorio D de electronica | Joserh, Alex, Arnold |
| 4 | Joaquin baja al primer piso | Joserh, Jean, Arnold |
| 5 | Kent muevete al aula info 6 | Joserh, Jean, Joaquin |
| 6 | Joserh detente | Jean, Joaquin, Alex |
| 7 | Jean para ahi | Joaquin, Alex, Arnold |
| 8 | todos quietos | Joserh, Alex, Arnold |
| 9 | Alex no te muevas | Joserh, Jean, Arnold |
| 10 | Jean sigue a Joserh | Joserh, Jean, Joaquin |
| 11 | Arnold acompana a Alex | Jean, Joaquin, Alex |
| 12 | Joaquin ve detras de Jean | Joaquin, Alex, Arnold |
| 13 | Joserh siguete a ti mismo | Joserh, Alex, Arnold |
| 14 | inspecciona el laboratorio A | Joserh, Jean, Arnold |
| 15 | revisa la sala de profesores | Joserh, Jean, Joaquin |
| 16 | muestrame la salida principal | Jean, Joaquin, Alex |
| 17 | examina a Arnold | Joaquin, Alex, Arnold |
| 18 | donde esta Jean | Joserh, Alex, Arnold |
| 19 | localiza a Joaquin | Joserh, Jean, Arnold |
| 20 | ubica el departamento academico | Joserh, Jean, Joaquin |
| 21 | encuentra a Alex y a Arnold | Jean, Joaquin, Alex |
| 22 | evacuen todos | Joaquin, Alex, Arnold |
| 23 | inicia la evacuacion del edificio | Joserh, Alex, Arnold |
| 24 | Joserh evacua por la salida posterior | Joserh, Jean, Arnold |
| 25 | Jean sal por el puente del segundo piso | Joserh, Jean, Joaquin |
| 26 | bloquea la escalera posterior | Jean, Joaquin, Alex |
| 27 | cierra la salida del hall derecho | Joaquin, Alex, Arnold |
| 28 | desbloquea la escalera posterior | Joserh, Alex, Arnold |
| 29 | bloquea la escalera principal y la escalera posterior | Joserh, Jean, Arnold |
| 30 | bloquea el laboratorio C | Joserh, Jean, Joaquin |
| 31 | enciende las luces de emergencia | Jean, Joaquin, Alex |
| 32 | apaga las luces | Joaquin, Alex, Arnold |
| 33 | prende la linterna | Joserh, Alex, Arnold |
| 34 | activa la iluminacion normal | Joserh, Jean, Arnold |
| 35 | cual es el estado de la evacuacion | Joserh, Jean, Joaquin |
| 36 | cuantas personas faltan evacuar | Jean, Joaquin, Alex |
| 37 | dame un reporte de la situacion | Joaquin, Alex, Arnold |
| 38 | como va todo | Joserh, Alex, Arnold |
| 39 | compara las rutas a la salida principal y a la salida posterior | Joserh, Jean, Arnold |
| 40 | que ruta es mejor para Jean | Joserh, Jean, Joaquin |
| 41 | cual salida esta mas cerca | Jean, Joaquin, Alex |
| 42 | compara la escalera principal con la posterior | Joaquin, Alex, Arnold |
| 43 | Joserh ve al incendio | Joserh, Alex, Arnold |
| 44 | manda a todos al aula de fisica | Joserh, Jean, Arnold |
| 45 | Pedro ve al laboratorio C | Joserh, Jean, Joaquin |
| 46 | ve al cuarto piso | Jean, Joaquin, Alex |
| 47 | hazme un sandwich | Joaquin, Alex, Arnold |
| 48 | apaga las luces de emergencia | Joserh, Alex, Arnold |
| 49 | Dirigete al laboratorio, verifica si la salida esta bloqueada y busca una ruta alternativa | Joserh, Jean, Arnold |
| 50 | Simula un incendio cerca de la escalera y dime cuantos agentes no pueden evacuar | Joserh, Jean, Joaquin |
| 51 | Acompana al avatar mas alejado de la salida y explica por que elegiste esa ruta | Jean, Joaquin, Alex |
| 52 | Apaga las luces principales, activa las de emergencia y compara la visibilidad | Joaquin, Alex, Arnold |
| 53 | Detente, cancela la orden anterior y dime tu posicion actual | Joserh, Alex, Arnold |
| 54 | Se ha producido un incendio en el acceso principal. Identifica a las personas en mayor riesgo, calcula rutas alternativas y explicame tu decision | Joserh, Jean, Arnold |

## Formato de los archivos

- **WAV PCM, 16 000 Hz, mono, 16 bits.** Es lo que usa Whisper; otro formato se convierte.
- **Nombre = número de la frase**, sin ceros a la izquierda: `0.wav`, `5.wav`, `54.wav`.
- **Ruta:** `data/voz/<integrante>/<n>.wav`, con la carpeta en minúsculas y sin tildes: `joserh`, `jean`, `joaquin`, `alex`, `arnold`.
- **Un archivo por frase**, con medio segundo de silencio antes y después.
- Graba en un lugar **silencioso**, a 30–50 cm del micrófono y con voz normal. El ruido (blanco a 20 dB y murmullo a 10 y 5 dB) lo añade `voice_eval`, así que no hay que grabar con ruido.
- Sirve el celular: graba en cualquier formato, nombra cada archivo con su número y convierte toda la carpeta con `tools/voz/convertir.sh <carpeta_origen> <integrante>`, que usa `ffmpeg -i N.m4a -ar 16000 -ac 1 -sample_fmt s16 N.wav`.
- Otra opción: en la consola de voz del simulador, marca «Autorizo usar el micrófono» y «Guardar grabaciones», y luego renombra los archivos `turno_k.wav` según la tabla.

Luego ejecuta `./build/voice_eval`. Detecta las carpetas, evalúa a cada hablante en las 4 condiciones de ruido y escribe `results/voice_eval_audio.json`.
