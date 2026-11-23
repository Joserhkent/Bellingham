# Guion de grabación — Joserh Kent

Graba **33 frases**. Cada una va en su propio archivo, con el **número exacto** de la columna «Archivo». Guarda todo en la carpeta `data/voz/joserh/`.

Habla como operador del simulador: le das órdenes a los avatares. Si una frase nombra a tu propio personaje («Joserh, detente»), es normal: la dice el operador, no el avatar.

| Archivo | Lee exactamente esto | Nota |
|---|---|---|
| `0.wav` | Joserh ve al laboratorio C |  |
| `3.wav` | Arnold anda al laboratorio D de electronica |  |
| `4.wav` | Joaquin baja al primer piso |  |
| `5.wav` | Kent muevete al aula info 6 | «Kent» es el apellido de Joserh: prueba que el sistema reconoce a un integrante por su apellido. |
| `8.wav` | todos quietos |  |
| `9.wav` | Alex no te muevas |  |
| `10.wav` | Jean sigue a Joserh |  |
| `13.wav` | Joserh siguete a ti mismo | Debe RECHAZARSE: nadie puede seguirse a sí mismo. |
| `14.wav` | inspecciona el laboratorio A |  |
| `15.wav` | revisa la sala de profesores |  |
| `18.wav` | donde esta Jean |  |
| `19.wav` | localiza a Joaquin |  |
| `20.wav` | ubica el departamento academico |  |
| `23.wav` | inicia la evacuacion del edificio |  |
| `24.wav` | Joserh evacua por la salida posterior |  |
| `25.wav` | Jean sal por el puente del segundo piso | Debe RECHAZARSE: el puente del piso 2 no llega al suelo. |
| `28.wav` | desbloquea la escalera posterior |  |
| `29.wav` | bloquea la escalera principal y la escalera posterior | Debe RECHAZARSE: bloquear las dos escaleras dejaría los pisos 2 y 3 sin salida. |
| `30.wav` | bloquea el laboratorio C | Debe RECHAZARSE: hay personas dentro del laboratorio C. |
| `33.wav` | prende la linterna |  |
| `34.wav` | activa la iluminacion normal |  |
| `35.wav` | cual es el estado de la evacuacion |  |
| `38.wav` | como va todo |  |
| `39.wav` | compara las rutas a la salida principal y a la salida posterior |  |
| `40.wav` | que ruta es mejor para Jean |  |
| `43.wav` | Joserh ve al incendio | Debe RECHAZARSE: no se envía a nadie hacia el fuego. |
| `44.wav` | manda a todos al aula de fisica | Debe PEDIR ACLARACIÓN: hay aula de física en el piso 1 y en el 2. |
| `45.wav` | Pedro ve al laboratorio C | Debe RECHAZARSE: «Pedro» no es integrante del equipo (prueba de nombre desconocido). |
| `48.wav` | apaga las luces de emergencia | Debe RECHAZARSE durante una evacuación. |
| `49.wav` | Dirigete al laboratorio, verifica si la salida esta bloqueada y busca una ruta alternativa | Orden compuesta del enunciado (9.4 / prueba final). |
| `50.wav` | Simula un incendio cerca de la escalera y dime cuantos agentes no pueden evacuar | Orden compuesta del enunciado (9.4 / prueba final). |
| `53.wav` | Detente, cancela la orden anterior y dime tu posicion actual | Orden compuesta del enunciado (9.4 / prueba final). |
| `54.wav` | Se ha producido un incendio en el acceso principal. Identifica a las personas en mayor riesgo, calcula rutas alternativas y explicame tu decision | Orden compuesta del enunciado (9.4 / prueba final). |

Formato: WAV, 16 000 Hz, mono, 16 bits (ver `docs/GUIONES_VOZ.md`).
