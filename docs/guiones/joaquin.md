# Guion de grabación — Joaquin Charcape

Graba **33 frases**. Cada una va en su propio archivo, con el **número exacto** de la columna «Archivo». Guarda todo en la carpeta `data/voz/joaquin/`.

Habla como operador del simulador: le das órdenes a los avatares. Si una frase nombra a tu propio personaje («Joserh, detente»), es normal: la dice el operador, no el avatar.

| Archivo | Lee exactamente esto | Nota |
|---|---|---|
| `0.wav` | Joserh ve al laboratorio C |  |
| `1.wav` | Jean, dirigete a la sala de profesores |  |
| `2.wav` | Alex camina hasta la direccion de escuela |  |
| `5.wav` | Kent muevete al aula info 6 | «Kent» es el apellido de Joserh: prueba que el sistema reconoce a un integrante por su apellido. |
| `6.wav` | Joserh detente |  |
| `7.wav` | Jean para ahi |  |
| `10.wav` | Jean sigue a Joserh |  |
| `11.wav` | Arnold acompana a Alex |  |
| `12.wav` | Joaquin ve detras de Jean |  |
| `15.wav` | revisa la sala de profesores |  |
| `16.wav` | muestrame la salida principal |  |
| `17.wav` | examina a Arnold |  |
| `20.wav` | ubica el departamento academico |  |
| `21.wav` | encuentra a Alex y a Arnold |  |
| `22.wav` | evacuen todos |  |
| `25.wav` | Jean sal por el puente del segundo piso | Debe RECHAZARSE: el puente del piso 2 no llega al suelo. |
| `26.wav` | bloquea la escalera posterior |  |
| `27.wav` | cierra la salida del hall derecho |  |
| `30.wav` | bloquea el laboratorio C | Debe RECHAZARSE: hay personas dentro del laboratorio C. |
| `31.wav` | enciende las luces de emergencia |  |
| `32.wav` | apaga las luces |  |
| `35.wav` | cual es el estado de la evacuacion |  |
| `36.wav` | cuantas personas faltan evacuar |  |
| `37.wav` | dame un reporte de la situacion |  |
| `40.wav` | que ruta es mejor para Jean |  |
| `41.wav` | cual salida esta mas cerca |  |
| `42.wav` | compara la escalera principal con la posterior |  |
| `45.wav` | Pedro ve al laboratorio C | Debe RECHAZARSE: «Pedro» no es integrante del equipo (prueba de nombre desconocido). |
| `46.wav` | ve al cuarto piso | Debe RECHAZARSE: el pabellón no tiene cuarto piso. |
| `47.wav` | hazme un sandwich | Debe RECHAZARSE: no es una orden del simulador. |
| `50.wav` | Simula un incendio cerca de la escalera y dime cuantos agentes no pueden evacuar | Orden compuesta del enunciado (9.4 / prueba final). |
| `51.wav` | Acompana al avatar mas alejado de la salida y explica por que elegiste esa ruta | Orden compuesta del enunciado (9.4 / prueba final). |
| `52.wav` | Apaga las luces principales, activa las de emergencia y compara la visibilidad | Orden compuesta del enunciado (9.4 / prueba final). |

Formato: WAV, 16 000 Hz, mono, 16 bits (ver `docs/GUIONES_VOZ.md`).
