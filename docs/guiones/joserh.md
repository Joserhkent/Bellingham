# Guion de grabación — Joserh Kent

Graba **33 frases**. Cada una va en su propio archivo, con el **número exacto** de la columna «Archivo». Guarda todo en la carpeta `data/voz/joserh/`.

Habla como operador del simulador: le das órdenes a los avatares. Si una frase nombra a tu propio personaje («Joserh, detente»), es normal: la dice el operador, no el avatar.

| Archivo | Lee exactamente esto | Nota |
|---|---|---|
| `0.wav` | Joserh ve al laboratorio C |  |
| `3.wav` | Arnold anda al laboratorio D de electrónica |  |
| `4.wav` | Joaquin baja al primer piso |  |
| `5.wav` | Kent muévete al aula info 6 | «Kent» es el apellido de Joserh: prueba que el sistema reconoce a un integrante por su apellido. |
| `8.wav` | Todos quietos |  |
| `9.wav` | Alex no te muevas |  |
| `10.wav` | Jean sigue a Joserh |  |
| `13.wav` | Joserh síguete a ti mismo | Debe RECHAZARSE: nadie puede seguirse a sí mismo. |
| `14.wav` | Inspecciona el laboratorio A |  |
| `15.wav` | Revisa la sala de profesores |  |
| `18.wav` | ¿Dónde está Jean? |  |
| `19.wav` | Localiza a Joaquin |  |
| `20.wav` | Ubica el departamento académico |  |
| `23.wav` | Inicia la evacuación del edificio |  |
| `24.wav` | Joserh evacúa por la salida posterior |  |
| `25.wav` | Jean sal por el puente del segundo piso | Debe RECHAZARSE: el puente del piso 2 no llega al suelo. |
| `28.wav` | Desbloquea la escalera posterior |  |
| `29.wav` | Bloquea la escalera principal y la escalera posterior | Debe RECHAZARSE: bloquear las dos escaleras dejaría los pisos 2 y 3 sin salida. |
| `30.wav` | Bloquea el laboratorio C | Debe RECHAZARSE: hay personas dentro del laboratorio C. |
| `33.wav` | Prende la linterna |  |
| `34.wav` | Activa la iluminación normal |  |
| `35.wav` | ¿Cuál es el estado de la evacuación? |  |
| `38.wav` | ¿Cómo va todo? |  |
| `39.wav` | Compara las rutas a la salida principal y a la salida posterior |  |
| `40.wav` | ¿Qué ruta es mejor para Jean? |  |
| `43.wav` | Joserh ve al incendio | Debe RECHAZARSE: no se envía a nadie hacia el fuego. |
| `44.wav` | Manda a todos al aula de física | Debe PEDIR ACLARACIÓN: hay aula de física en el piso 1 y en el 2. |
| `45.wav` | Pedro ve al laboratorio C | Debe RECHAZARSE: «Pedro» no es integrante del equipo (prueba de nombre desconocido). |
| `48.wav` | Apaga las luces de emergencia | Debe RECHAZARSE durante una evacuación. |
| `49.wav` | Dirígete al laboratorio, verifica si la salida está bloqueada y busca una ruta alternativa | Orden compuesta del enunciado (9.4 / prueba final). |
| `50.wav` | Simula un incendio cerca de la escalera y dime cuántos agentes no pueden evacuar | Orden compuesta del enunciado (9.4 / prueba final). |
| `53.wav` | Detente, cancela la orden anterior y dime tu posición actual | Orden compuesta del enunciado (9.4 / prueba final). |
| `54.wav` | Se ha producido un incendio en el acceso principal. Identifica a las personas en mayor riesgo, calcula rutas alternativas y explícame tu decisión | Orden compuesta del enunciado (9.4 / prueba final). |

Formato: WAV, 16 000 Hz, mono, 16 bits (ver `docs/GUIONES_VOZ.md`).
