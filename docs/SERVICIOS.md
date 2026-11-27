# Servicios, costos, límites y privacidad

**Proyecto:** Gemelo Digital Inteligente del Pabellón de Informática (UNT, Computación Gráfica 2026)
**Requisitos cubiertos:** sección 3 (credenciales fuera del repositorio, comunicación segura, límites de costo,
modo de prueba sin servicios externos) y sección 9.5 (consentimiento, almacenamiento mínimo, eliminación,
servicios, costos, límites y retención, continuidad ante fallos).

---

## 1. Servicios que usa la aplicación

| Módulo | Servicio | Dónde se ejecuta | ¿Necesita red? | Costo |
|---|---|---|---|---|
| STT | whisper.cpp v1.9.5, modelo `ggml-small-q5_1` (MIT) | Local, CPU | No | 0 |
| Interpretación | Intérprete local de reglas (`RuleInterpreter`) | Local | No | 0 |
| Interpretación (opcional) | API de Claude, modelo `claude-opus-5-5`, salida JSON con esquema | Remoto (Anthropic) | Sí, HTTPS | De pago, con tope por sesión (sección 3) |
| TTS | espeak-ng (GPL), voz `es-419` | Local | No | 0 |
| Visemas | Pista de fonemas de espeak-ng | Local | No | 0 |
| Modelado (fuera de la app) | Blender 5.x en modo `-b` | Local | No | 0 |

El único servicio externo es la IA, y es **opcional**. Sin `ANTHROPIC_API_KEY`, con la casilla «Modo sin
conexión» o al alcanzar el tope de costo, la aplicación usa el intérprete local. Ese es el **modo de prueba sin
servicios externos** que pide la sección 3: el render, la simulación, la voz (Whisper y espeak-ng) y las 10
intenciones siguen funcionando.

## 2. Credenciales y comunicación segura

- La clave se lee **solo** de la variable de entorno `ANTHROPIC_API_KEY` (`src/voice/LlmInterpreter.cpp`). No hay
  claves en el código ni en el repositorio; `.gitignore` excluye `.env`, `*.key`, `*.pem` y `secrets.json`.
- Para la sustentación: `export ANTHROPIC_API_KEY=...` en la terminal, nunca en un archivo versionado.
- Conexión HTTPS con libcurl a `api.anthropic.com`, con la verificación de certificado TLS que libcurl trae
  activada por defecto (el código no la desactiva).
- Tiempo de conexión máximo 2,5 s y tiempo total 8 s. Si se vence, se usa el intérprete local en ese mismo turno.

## 3. Costos y límites

Precios de lista de `claude-opus-5-5` (noviembre de 2026), en USD por millón de tokens:

| Concepto | USD / M tokens |
|---|---:|
| Entrada | 4,00 |
| Salida | 20,00 |
| Lectura de caché | 0,20 |
| Escritura de caché (5 min) | 5,00 |

**Costo estimado por orden de voz:** el prompt de sistema, el catálogo del edificio, el esquema JSON y el estado
de la simulación suman unos 4 000 tokens de entrada; la respuesta, con razonamiento en esfuerzo bajo, unos 300 a
800 tokens. Eso da del orden de **0,02 a 0,03 USD por orden**. El peor caso, una respuesta que llegue al
`max_tokens` de 4 096, cuesta unos 0,10 USD. Son estimaciones: la consola muestra el costo **medido** con el campo
`usage` de cada respuesta.

**Límites que impone el código** (`LlmInterpreter::Config`):

| Límite | Valor por defecto | Variable de entorno | Al alcanzarlo |
|---|---|---|---|
| Llamadas por sesión | 150 | `GRAFIK_CLAUDE_MAX_LLAMADAS` | Intérprete local, con el motivo en el registro |
| Gasto por sesión | 2,00 USD | `GRAFIK_CLAUDE_MAX_USD` | Intérprete local, con el motivo en el registro |
| Tokens de salida por llamada | 4 096 | (en el código) | Respuesta descartada e intérprete local |
| Tiempo por llamada | 8 s | (en el código) | Intérprete local |
| Esfuerzo de razonamiento | `low` | `GRAFIK_CLAUDE_EFFORT` | — |

Con los valores por defecto, una sesión no puede gastar más de unos 2 USD; una sustentación típica (20 a 40
órdenes) cuesta menos de 1 USD. En la consola de voz (F3) se ve, por ejemplo, «Claude claude-opus-5-5 (12/150
llamadas, 0 fallos, 0.284 de 2.00 USD)».

## 4. Qué datos salen del equipo

| Dato | ¿Sale? | Detalle |
|---|---|---|
| Audio del micrófono | **No** | Whisper transcribe en el equipo |
| Rostro y fotografías | **No** | Nunca entran a la aplicación; las fotos originales están en `data/avatares/` (ignorado por git) |
| Transcripción de la orden | Solo con la IA activa | Texto de la orden; no identifica a quién habla |
| Resumen del estado de la simulación | Solo con la IA activa | Posiciones, ambientes, salidas y bloqueos del modelo, y los nombres de los avatares (que son los de los 5 integrantes) |

**Retención en el proveedor:** lo que se envía a la API queda sujeto a la política comercial de retención de
datos de Anthropic vigente al momento de la sustentación. Hay que revisarla antes de usar la IA con voluntarios
(Privacy Center de Anthropic) y, si alguien no está de acuerdo, usar el modo sin conexión. No se envían audio,
imágenes ni datos de los voluntarios.

## 5. Datos que se guardan en el equipo

| Dato | Dónde | Cuándo se guarda | Cómo se borra |
|---|---|---|---|
| Registro de órdenes (transcripción, intención, resultado, latencias) | `logs/voz/interacciones_<fecha>.csv` | Siempre que se usa la consola | Botón «Borrar todo (audio + transcripciones)» en la pestaña Privacidad |
| Audio de los turnos | `logs/voz/audio/turno_N.wav` | Solo con «Autorizo usar el microfono» **y** «Guardar grabaciones de cada turno» marcados | El mismo botón |
| Grabaciones de los guiones | `data/voz/<hablante>/` | Las graba cada hablante (ver `docs/GUIONES_VOZ.md`) | `rm -r data/voz/<hablante> data/voz/<hablante>_ruido` |
| Fotos para los avatares | `data/avatares/` | Las aporta cada integrante | Borrando la carpeta del integrante |

Nada de esto se versiona: `logs/`, `data/` y `*.wav` están en `.gitignore`. El micrófono no se abre sin el
consentimiento marcado en la consola.

**Consentimiento:** cada hablante y cada integrante digitalizado firma una autorización antes de grabar o
fotografiar (texto en `docs/GUIONES_VOZ.md` y en `docs/avatares/GUIA_DIGITALIZACION_AVATARES.md`). Las
grabaciones y fotos se borran al terminar el curso o cuando la persona lo pida.

## 6. Continuidad ante fallos

| Falla | Qué hace la aplicación |
|---|---|
| Sin red, clave inválida, error HTTP, tiempo vencido o tope de costo | Intérprete local en el mismo turno; la consola y el registro dicen por qué |
| Sin micrófono o sin consentimiento | Entrada escrita en la consola |
| Whisper no carga | Entrada escrita |
| Sin espeak-ng o sin salida de audio | Respuesta en pantalla (subtítulos) |
| Cualquiera de las anteriores | El render y la simulación siguen; los comandos críticos (evacuar, apagón, luces, bloqueos, incendio o sismo en un lugar) están en el teclado y en el panel docente (F4) |

La respuesta hablada se construye con los resultados del motor (ruta A*, ocupación, estado de salidas). La IA
solo propone un JSON que se valida dos veces; nunca se ejecuta código generado por la IA ni se afirma una acción
que el motor no ejecutó.
