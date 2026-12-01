# Guiones de voz

Archivo generado por `tools/voz/generar_guiones.py` a partir de `tests/data/voice_corpus.json` y `tests/data/voice_libres.json`. No lo edites a mano: cambia el corpus y vuelve a generarlo.

**Versión para imprimir o enviar:** `docs/guiones/Guiones_de_voz.pdf`, un solo PDF con una sección por persona, generado con `tools/voz/guiones_pdf.py` (requiere `reportlab`).

**Nadie se nombra a sí mismo.** Si una frase menciona a quien la graba, su guion la trae con el nombre de otro integrante (y la etiqueta esperada cambia igual, en `tests/data/voz_hablantes/`). Por eso las tablas de abajo son las frases base y cada guion personal puede variar en el nombre.

## Qué pide el enunciado y cómo se cubre

| Requisito (9.2 / 9.3) | Cómo se cubre |
|---|---|
| Al menos tres hablantes voluntarios | Graban los 5 integrantes (con 3 completos ya se cumple). |
| Diez intenciones con formulaciones alternativas | Bloque A: de 4 a 6 formulaciones por intención. Bloque B: formulaciones de cada hablante, que el sistema nunca vio. |
| Condiciones de ruido diferenciadas | Bloque A con ruido sintético controlado (limpio, blanco 20 dB, murmullo 10 y 5 dB) y bloque C con ruido real. |
| Matriz de confusión / tabla de errores | `results/voice_eval_confusion.txt`, una para el guion fijo y otra para la formulación libre. |
| Tasa de éxito, rechazo correcto | `results/voice_eval_audio.json`, por hablante y condición. |
| Latencia de fin de habla a acción | Bloque D, registrada en `logs/voz/interacciones_<fecha>.csv`. |
| Comparar con y sin sincronía labial | Bloque D, los tres modos de la consola. |

## Diseño

- **Bloque A, guion fijo (30 frases):** todos graban todas (cambiando el nombre propio por el de un compañero). Al ser un diseño cruzado (cada hablante dice las mismas frases), la diferencia entre hablantes no se confunde con la dificultad de las frases.
- **Bloque B, con sus propias palabras (6 consignas):** mide la generalización. El bloque A se escribió mientras se ajustaba el intérprete local, así que su 100 % en texto está sobreajustado. **No se debe ajustar el intérprete mirando estas grabaciones.**
- **Bloque C, ruido real (5 frases):** una por intención y un rechazo, en un lugar ruidoso.
- **Bloque D, en vivo (5 órdenes de la sección 9.4):** con el micrófono en el simulador.
- El orden de lectura está barajado por hablante para que el cansancio no caiga siempre en las mismas frases.

## Guiones

- [Joserh Kent](guiones/joserh.md) → `data/voz/joserh/` y `data/voz/joserh_ruido/`
- [Jean Pierre](guiones/jean.md) → `data/voz/jean/` y `data/voz/jean_ruido/`
- [Joaquin Charcape](guiones/joaquin.md) → `data/voz/joaquin/` y `data/voz/joaquin_ruido/`
- [Alex Velasquez](guiones/alex.md) → `data/voz/alex/` y `data/voz/alex_ruido/`
- [Arnold Vasquez](guiones/arnold.md) → `data/voz/arnold/` y `data/voz/arnold_ruido/`

## Consentimiento (9.5)

Antes de grabar, cada hablante firma una línea como esta (papel o mensaje escrito, que guarda el líder):

> Autorizo que mi voz se grabe para evaluar el reconocimiento de voz del proyecto de Computación Gráfica 2026. Las grabaciones se guardan solo en la computadora del equipo, no se suben al repositorio (`data/voz/` y `*.wav` están en `.gitignore`) y se borran al terminar el curso o cuando lo pida.

Para borrar las grabaciones de alguien: `rm -r data/voz/<hablante> data/voz/<hablante>_ruido`. Los registros de la consola se borran con «Borrar todo» en la pestaña de privacidad.

## Formato de los archivos

- **WAV PCM, 16 000 Hz, mono, 16 bits.** `tools/voz/convertir.sh` convierte cualquier formato del celular (necesita `ffmpeg` o GStreamer: `sudo apt install ffmpeg`).
- **Nombres:** `N.wav` para los bloques A y C, `LN.wav` para el bloque B; sin ceros a la izquierda.
- **Carpetas:** en minúsculas y sin tildes: `data/voz/jean/`, `data/voz/jean_ruido/`.

## Evaluar

```bash
./build/voice_eval          # results/voice_eval_audio.json y results/voice_eval_confusion.txt
GRAFIK_EVAL_FALLOS=1 ./build/voice_eval   # además lista cada fallo con lo que oyó Whisper
```

`voice_eval` detecta las carpetas solo: las normales se evalúan en las 4 condiciones de ruido sintético, las `_ruido` tal como se grabaron, y los archivos `L*.wav` aparte, como «libres». Si falta una frase, se omite.

## Frases del bloque A

| N.º | Frase | Intención esperada | ¿Se ejecuta? |
|---|---|---|---|
| 0 | Joserh ve al laboratorio C | moverse | sí |
| 2 | Alex camina hasta la dirección de escuela | moverse | sí |
| 6 | Joserh detente | detenerse | sí |
| 8 | Todos quietos | detenerse | sí |
| 10 | Jean sigue a Joserh | seguir | sí |
| 11 | Arnold acompaña a Alex | seguir | sí |
| 14 | Inspecciona el laboratorio A | inspeccionar | sí |
| 15 | Revisa la sala de profesores | inspeccionar | sí |
| 18 | ¿Dónde está Jean? | localizar | sí |
| 19 | Localiza a Joaquin | localizar | sí |
| 22 | Evacúen todos | evacuar | sí |
| 24 | Joserh evacúa por la salida del hall izquierdo | evacuar | sí |
| 26 | Bloquea la escalera posterior | bloquear_ruta | sí |
| 27 | Cierra la salida del hall izquierdo | bloquear_ruta | sí |
| 31 | Enciende las luces de emergencia | activar_luces | sí |
| 32 | Apaga las luces | activar_luces | sí |
| 35 | ¿Cuál es el estado de la evacuación? | consultar_estado | sí |
| 36 | ¿Cuántas personas faltan evacuar? | consultar_estado | sí |
| 39 | Compara las rutas a la salida principal y a la salida del hall izquierdo | comparar_rutas | sí |
| 41 | ¿Cuál salida está más cerca? | comparar_rutas | sí |
| 30 | Bloquea el laboratorio C | bloquear_ruta | no (rechazo correcto) |
| 43 | Joserh ve al incendio | moverse | no (rechazo correcto) |
| 44 | Manda a todos al aula de física | moverse | no (rechazo correcto) |
| 45 | Pedro ve al laboratorio C | moverse | no (rechazo correcto) |
| 47 | Hazme un sándwich | desconocido | no (rechazo correcto) |
| 49 | Dirígete al laboratorio, verifica si la salida está bloqueada y busca una ruta alternativa | moverse | sí |
| 50 | Simula un incendio cerca de la escalera y dime cuántos agentes no pueden evacuar | simular_emergencia | sí |
| 51 | Acompaña al avatar más alejado de la salida y explica por qué elegiste esa ruta | seguir | sí |
| 52 | Apaga las luces principales, activa las de emergencia y compara la visibilidad | activar_luces | sí |
| 53 | Detente, cancela la orden anterior y dime tu posición actual | detenerse | sí |

## Órdenes adicionales para las instalaciones actuales

| N.º | Frase | Destino esperado |
|---|---|---|
| 55 | Joserh, ve al laboratorio B | P3_LAB_A_REPLICA |
| 56 | Jean, camina hasta Info 2 | P3_INFO_2 |
| 57 | Joaquin, dirígete al aula Info 3 | P3_INFO_3 |
| 58 | Alex, ve al aula Info 5 | P3_AULA_INFO_5 |
| 59 | Arnold, ve a Dirección de Escuela | P3_DIRECCION_ESCUELA |
| 60 | Joserh, ve a la escalera principal | ESCALERA_PRINCIPAL |
| 61 | Alex, ve a las escaleras | @generica |
| 62 | Jean, sube al tercer piso | 3 |
| 63 | Arnold, baja al segundo piso | 2 |

## Consignas del bloque B

| Archivo | Consigna | Intención esperada | ¿Se ejecuta? |
|---|---|---|---|
| L0 | Pide que Alex vaya a la sala de profesores. | moverse | sí |
| L3 | Pide que alguien revise el laboratorio C. | inspeccionar | sí |
| L5 | Ordena que todas las personas salgan del edificio. | evacuar | sí |
| L7 | Pide que se enciendan las luces de emergencia. | activar_luces | sí |
| L9 | Pregunta qué salida conviene más: la principal o la posterior. | comparar_rutas | sí |
| L11 | Pide algo que no tenga nada que ver con el simulador, por ejemplo que ponga música (debe rechazarse). | desconocido | no |
