# Guion de grabación — Joaquin Charcape

Graba **33 frases**. Cada una va en su propio archivo, con el **número exacto** de la columna «Archivo». Guarda todo en la carpeta `data/voz/joaquin/`.

Habla como operador del simulador: le das órdenes a los avatares. Si una frase nombra a tu propio personaje («Joserh, detente»), es normal: la dice el operador, no el avatar.

| Archivo | Lee exactamente esto | Nota |
|---|---|---|
| `0.wav` | Joserh ve al laboratorio C |  |
| `1.wav` | Jean, dirígete a la sala de profesores |  |
| `2.wav` | Alex camina hasta la dirección de escuela |  |
| `5.wav` | Kent muévete al aula info 6 | «Kent» es el apellido de Joserh: prueba que el sistema reconoce a un integrante por su apellido. |
| `6.wav` | Joserh detente |  |
| `7.wav` | Jean para ahí |  |
| `10.wav` | Jean sigue a Joserh |  |
| `11.wav` | Arnold acompaña a Alex |  |
| `12.wav` | Joaquin ve detrás de Jean |  |
| `15.wav` | Revisa la sala de profesores |  |
| `16.wav` | Muéstrame la salida principal |  |
| `17.wav` | Examina a Arnold |  |
| `20.wav` | Ubica el departamento académico |  |
| `21.wav` | Encuentra a Alex y a Arnold |  |
| `22.wav` | Evacúen todos |  |
| `25.wav` | Jean sal por el puente del segundo piso | Debe RECHAZARSE: el puente del piso 2 no llega al suelo. |
| `26.wav` | Bloquea la escalera posterior |  |
| `27.wav` | Cierra la salida del hall derecho |  |
| `30.wav` | Bloquea el laboratorio C | Debe RECHAZARSE: hay personas dentro del laboratorio C. |
| `31.wav` | Enciende las luces de emergencia |  |
| `32.wav` | Apaga las luces |  |
| `35.wav` | ¿Cuál es el estado de la evacuación? |  |
| `36.wav` | ¿Cuántas personas faltan evacuar? |  |
| `37.wav` | Dame un reporte de la situación |  |
| `40.wav` | ¿Qué ruta es mejor para Jean? |  |
| `41.wav` | ¿Cuál salida está más cerca? |  |
| `42.wav` | Compara la escalera principal con la posterior |  |
| `45.wav` | Pedro ve al laboratorio C | Debe RECHAZARSE: «Pedro» no es integrante del equipo (prueba de nombre desconocido). |
| `46.wav` | Ve al cuarto piso | Debe RECHAZARSE: el pabellón no tiene cuarto piso. |
| `47.wav` | Hazme un sándwich | Debe RECHAZARSE: no es una orden del simulador. |
| `50.wav` | Simula un incendio cerca de la escalera y dime cuántos agentes no pueden evacuar | Orden compuesta del enunciado (9.4 / prueba final). |
| `51.wav` | Acompaña al avatar más alejado de la salida y explica por qué elegiste esa ruta | Orden compuesta del enunciado (9.4 / prueba final). |
| `52.wav` | Apaga las luces principales, activa las de emergencia y compara la visibilidad | Orden compuesta del enunciado (9.4 / prueba final). |

Formato: WAV, 16 000 Hz, mono, 16 bits (ver `docs/GUIONES_VOZ.md`).
