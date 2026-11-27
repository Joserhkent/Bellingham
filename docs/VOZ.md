# Consola multimodal de voz (sección 9 del enunciado)

## Cadena

```
micrófono (miniaudio, 16 kHz) ─► VAD adaptativo / pulsar-para-hablar (Z)
   ─► Whisper (whisper.cpp v1.9.5, ggml-small-q5_1, hilo propio, cancelable)
   ─► intérprete: Claude (salida JSON con esquema) ── si falla o no hay red/clave ─► reglas locales
   ─► CommandValidator (esquema, permisos, ids, pisos, campos obligatorios, ambigüedad)
   ─► CommandExecutor  (precondiciones contra el estado REAL del motor; es el único que ejecuta)
   ─► respuesta construida con datos del motor ─► espeak-ng (es-419, una voz por integrante)
   ─► pista de fonemas ─► visemas sobre los shape keys del integrante que responde
```

Archivos: `src/voice/` (captura, STT, TTS, visemas, intérpretes, validador, registro, pipeline),
`src/app/CommandExecutor.*` (ejecución), `src/ui/VoicePanel.*` (consola).

## Requisitos y dónde se cumplen

| Req. | Implementación |
|---|---|
| STT real | `SpeechToText` (whisper.cpp). Sesgo de vocabulario con los nombres reales de ambientes, salidas e integrantes (`VoiceContext::whisperPrompt`). Confianza = media geométrica de p(token); bajo 0.35 se pide repetir. |
| Turnos y cancelación | Pulsar-para-hablar o manos libres con umbral adaptativo al ruido; semidúplex en manos libres (no se escucha mientras el asistente habla) con interrupción opcional (*barge-in*). Botón/acción "Cancelar" aborta STT, IA y TTS. |
| IA con salida estructurada | `LlmInterpreter`: API de Claude por HTTP (libcurl), modelo `claude-opus-5-5`, `output_config.format = json_schema` con las 10 intenciones canónicas. La clave **solo** se lee de `ANTHROPIC_API_KEY`. |
| Validación | `CommandValidator`: intención conocida, ids existentes en el catálogo del motor, pisos 1-3, campos obligatorios, permisos por rol, agentes inexistentes → aclaración ("No reconozco a 'Pedro'"). |
| Rechazo de órdenes ambiguas o peligrosas | Ambiguas (sin destino, nombre desconocido, confianza baja) → se pide aclaración. Peligrosas → rechazo con motivo: destino en fuego o escombros, ruta por humo denso, evacuar por salida no a nivel de calle, bloquear la última salida del piso 3, cerrar un ambiente con gente dentro, desbloquear una escalera con escombros, encender luces durante un corte de energía, apagar luces de emergencia durante una alarma. |
| Solo el motor ejecuta | La IA solo propone un JSON; el ejecutor revalida contra el estado del simulador y es el único que cambia el mundo. |
| Respuestas con datos reales | Distancias y tiempos salen de la ruta A* real, ocupación de ambientes del simulador, estado de escaleras/salidas, evacuados, etc. |
| TTS en español, cancelable | espeak-ng en proceso (sin shell), una voz por integrante; la reproducción se corta al cancelar. |
| Sincronía labial | 10 categorías de visema derivadas de los fonemas de espeak-ng (≥ 6 exigidos) sobre 7 shape keys. Coarticulación: convolución analítica con ventana de Hann de 45 ms (sin saltos; pendiente máx. medida 0.044/ms). Modos: apagada, básica por letra (línea base) y por fonemas. |
| Desfase documentado | Desfase efectivo = desfase del usuario − latencia de salida medida del dispositivo (≈ 60 ms con PulseAudio). Ajustable en la consola (±200 ms). |
| Repetir | Tecla R o botón "Repetir". |
| Registro | `logs/voz/interacciones_<fecha>.csv`: hora, origen, transcripción, confianza STT, SNR, intérprete, intención, parámetros, validación, ejecutada, respuesta, error y latencias (STT, interpretación, ejecución, fin-de-habla→acción). |
| Modo sin conexión | Casilla "Modo sin conexión" o ausencia de clave/red → intérprete local de reglas. Whisper y espeak-ng son locales. |
| Continuidad ante fallos | Sin micrófono → entrada escrita; sin Whisper → texto; IA con error → reglas; sin TTS → respuesta en pantalla. Cada estado se muestra en la consola. |
| Privacidad | El micrófono no se abre sin consentimiento explícito; las grabaciones solo se guardan si se activa la casilla y se pueden borrar desde la consola. Solo el texto (no el audio) va a la IA. |

## Las 10 intenciones

`moverse`, `detenerse`, `seguir`, `inspeccionar`, `localizar`, `evacuar`, `bloquear_ruta`,
`luces`, `estado`, `comparar`. Ejemplos en `tests/data/voice_corpus.json`.

## Evaluación

| Prueba | Qué mide | Cómo ejecutar |
|---|---|---|
| `test_voice_commands` | Texto → intérprete local → validador → motor sobre 55 frases etiquetadas (10 deben rechazarse; 6 son las órdenes compuestas de 9.4 y de la prueba final). Matriz de confusión, tasa de éxito, rechazo correcto, aceptaciones indebidas. | `ctest -R voice` |
| `test_visemes` | ≥ 6 visemas, suavidad, reposo, alineación pista/audio. | `ctest -R visemes` |
| `voice_eval` | Audio → Whisper → cadena completa por hablante y nivel de ruido (limpio, blanco 20 dB, murmullo 10 y 5 dB). | `./build/voice_eval` |

**Advertencias honestas:**

1. El corpus de texto lo escribimos nosotros mismos mientras ajustábamos el intérprete; el 100 % en
   `test_voice_commands` está **sobreajustado** y no representa frases nuevas.
2. Si no existen grabaciones en `data/voz/<hablante>/<n>.wav`, `voice_eval` usa **3 voces sintéticas
   de espeak-ng**. Eso comprueba la cadena y el efecto del ruido, pero **no sustituye** la prueba con
   3 hablantes humanos que pide el enunciado.

### Cómo grabar a los hablantes reales

Todo está en `docs/GUIONES_VOZ.md` y en el guion de cada uno (`docs/guiones/<nombre>.md`, unos 15 minutos):

| Bloque | Qué se graba | Archivos | Qué mide |
|---|---|---|---|
| A | 30 frases del corpus (2 por intención, 5 rechazos y las 5 órdenes de 9.4), **todos los hablantes** (diseño cruzado) | `data/voz/<n>/N.wav` | Intención, éxito y rechazo por hablante en 4 condiciones de ruido sintético |
| B | 6 consignas dichas con sus propias palabras | `data/voz/<n>/LN.wav` | Generalización a frases que el intérprete nunca vio (no ajustar el intérprete con ellas) |
| C | 5 frases del bloque A en un lugar con ruido real | `data/voz/<n>_ruido/N.wav` | Robustez con ruido no sintético |
| D | 5 órdenes de la sección 9.4 por micrófono en el simulador | registro CSV automático | Latencia de fin de habla a acción y comparación de la sincronía labial |

Desde el celular: `tools/voz/convertir.sh <carpeta> <nombre>` (y `<nombre>_ruido` para el bloque C); necesita
`ffmpeg` o GStreamer. Luego `./build/voice_eval` → `results/voice_eval_audio.json` (secciones `condiciones`,
`libres` y `hablantes_info`) y `results/voice_eval_confusion.txt` (una matriz para el guion fijo y otra para las libres).

## Costo de la IA

Ver `docs/SERVICIOS.md`. Por sesión hay un tope de 150 llamadas y 2 USD (`GRAFIK_CLAUDE_MAX_LLAMADAS`,
`GRAFIK_CLAUDE_MAX_USD`); el costo se calcula con el campo `usage` de cada respuesta y se muestra en la consola.
Al llegar al tope se usa el intérprete local y se registra el motivo.
