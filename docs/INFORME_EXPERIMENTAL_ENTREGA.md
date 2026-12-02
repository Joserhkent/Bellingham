# Informe experimental de la entrega

grafiK, Computación Gráfica 2026, 1 de diciembre de 2026.

## Método

Compilación Release en Windows. Los tres escenarios usan 60 agentes de fondo y 5 integrantes. Se comparan las semillas 1000, 1001 y 1002. El tiempo total corresponde al último agente evacuado. Las corridas con agentes sin terminar se conservan en el análisis.

Comando ejecutado desde la raíz con Ninja: `build-win/run_experiments.exe 3 60 results/entrega`.

## Corridas de evacuación

| Escenario | Semilla | Evacuados | Incapacitados | Sin ruta | Sin terminar | Tiempo total (s) | Densidad máx. | Replanificaciones |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| incendio | 1000 | 63 | 1 | 0 | 1 | 271.849 | 3 | 323 |
| incendio | 1001 | 62 | 2 | 0 | 1 | 280.884 | 4 | 333 |
| incendio | 1002 | 60 | 1 | 0 | 4 | 294.257 | 3 | 1086 |
| sismo | 1000 | 64 | 0 | 0 | 1 | 219.07 | 3 | 292 |
| sismo | 1001 | 65 | 0 | 0 | 0 | 264.953 | 4 | 344 |
| sismo | 1002 | 62 | 0 | 0 | 3 | 259.596 | 4 | 859 |
| congestion | 1000 | 62 | 0 | 0 | 3 | 258.616 | 4 | 547 |
| congestion | 1001 | 64 | 0 | 0 | 1 | 302.732 | 4 | 378 |
| congestion | 1002 | 61 | 0 | 0 | 4 | 267.651 | 3 | 1098 |

En 15 pares con igual semilla, la diferencia máxima de tiempos registrada fue 0,000 s. La malla activa se comparó con Dijkstra y las pruebas comprobaron los bloqueos y una ruta alternativa.

## Cadena de voz y visemas

Piloto con 12 frases, voz sintética grave de eSpeak NG y Whisper Small cuantizado. Precisión de intención 58,3 %, ejecución correcta 50,0 % y latencia media del procesamiento 1664 ms. La muestra en limpio reúne las primeras frases del corpus, de las clases moverse, detenerse y seguir.

Los registros locales de uso del micrófono contienen 27 filas de voz en cuatro sesiones. Hubo 12 ejecuciones con latencia de fin de habla a acción, mediana 791 ms, media 1173,9 ms y rango de 598,3 a 5549,9 ms. Se adjunta el agregado sin texto ni audio. Los registros carecen del hablante, las condiciones de ruido y la intención esperada.

Las huellas SHA-256 de los modelos Base y Small presentes en el proyecto coinciden con los archivos publicados por whisper.cpp. [Base](https://huggingface.co/ggerganov/whisper.cpp/blob/main/ggml-base-q5_1.bin) y [Small](https://huggingface.co/ggerganov/whisper.cpp/blob/0b364b566045a405be7225ee1e415a073e04da77/ggml-small-q5_1.bin).

La tasa de rechazo rendida por el programa corresponde únicamente a esta muestra. La verificación de rechazo correcto requiere turnos inválidos etiquetados y se evalúa aparte. El informe de voz exige al menos tres hablantes consentidos con ruido diferenciado. Faltan los WAV, las condiciones de ruido y las etiquetas que permitan calcular las métricas por hablante.

Se adjuntan el JSON del piloto, matriz de confusión y seis mediciones de sincronía local por modo en labios.csv. El desfase se calcula sobre audio sintetizado por correlación de la envolvente con la apertura de la boca. Falta medir con micrófono y cámara el desfase físico.

## Rendimiento y límites

Los CSV incluyen tiempo de CPU del simulador y tiempos de búsqueda. El visor abrió con OpenGL 3.3 en GPU Intel. El informe experimental previo conserva el benchmark de FPS con Whisper y TTS como antecedente. Las pruebas de evacuación aprobaron y el ensayo de separación registró holguras mínimas negativas en congestión. Las diferencias de cotas y la falta de calibración de campo limitan la extrapolación de estos resultados.

Archivos en `docs/experimentos/entrega/`: resumen, variantes, rutas, reproducibilidad, visemas, serie temporal, eventos, métricas por agente y piloto de voz.
