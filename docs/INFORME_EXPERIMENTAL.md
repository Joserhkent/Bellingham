# Informe experimental

Generado por `tools/informe_experimental.py` a partir de los CSV de `docs/experimentos/`. Para repetirlo:

```bash
./build/run_experiments 30 60          # simulación, rutas, reproducibilidad y labios (unos 7 min)
GRAFIK_NO_VSYNC=1 ./build/grafiK --bench-voz results/bench_voz.csv   # rendimiento, con el equipo enchufado
cp results/experimentos/*.csv results/bench_voz.csv docs/experimentos/
python3 tools/informe_experimental.py
```

**Método.** Cada condición se repite con 15 o 30 semillas (1000, 1001, ...) y las variantes de un experimento comparten semillas, así que las
diferencias se calculan por pares. Los valores son media ± semiancho del IC 95 % (t de Student). Decimos que hay efecto solo si
el intervalo de la diferencia excluye el cero; no se corrige por comparaciones múltiples. Cada corrida tiene 60 agentes y 5 integrantes salvo que se indique.

## Resumen de hallazgos

1. 90 corridas base: 0 agentes sin terminar tras corregir el defecto descrito en E1 (antes 49 en 60 corridas).
2. Bloquear la escalera principal alarga la evacuación +38.1 [+27.9; +48.3] s.
3. Multiplicar por 3,5 la velocidad del humo cambia los incapacitados en +0.8 [+0.5; +1.1] por corrida.
4. El costo de congestión en A* **no** produjo mejora medible.
5. A* da el mismo óptimo que Dijkstra expandiendo el 53 % de los nodos.
6. La simulación es exactamente reproducible por semilla.

## E1. Los tres escenarios

| Escenario | Evacuados | Incapacitados | Sin ruta | Sin terminar | Tiempo total (s) | Tiempo medio (s) | p90 (s) |
|---|---:|---:|---:|---:|---:|---:|---:|
| incendio (n=30) | 96.8 % | 0.80 ± 0.38 | 1.30 ± 0.49 | 0 | 150.6 ± 11.2 | 61.4 ± 1.6 | 104.8 ± 3.9 |
| sismo (n=30) | 97.5 % | 0.00 ± 0.00 | 1.63 ± 1.37 | 0 | 178.7 ± 11.8 | 85.8 ± 2.3 | 138.3 ± 4.3 |
| congestion (n=30) | 100.0 % | 0.00 ± 0.00 | 0.00 ± 0.00 | 0 | 131.4 ± 8.0 | 59.3 ± 1.5 | 101.0 ± 4.2 |

![E1](experimentos/e1.svg)

"Sin ruta" son personas encerradas por fuego o escombros: el tiempo total solo cuenta a quienes salen.

### Defecto encontrado y corregido gracias a este experimento

| Mismas 20 semillas por escenario | Antes | Después |
|---|---:|---:|
| Agentes que nunca terminaban (de 3900) | 49 | 0 |
| Replanificaciones en sismo (media) | 285 | 32 |
| CPU de la corrida más lenta | 87.7 s | 2.8 s |

Causas: (1) un agente daba por alcanzada una esquina antes de ver el punto siguiente y la repulsión del muro equilibraba su avance;
(2) un vaivén sin avance neto no se detectaba como atasco; (3) un integrante que auxiliaba a alguien encerrado buscaba ruta en cada paso y nunca evacuaba.

## E2. ¿Cómo escala con la población? (congestión)

| Agentes + 5 | Tiempo total (s) | Tiempo medio (s) | Densidad máx. (p/m²) | CPU (ms) |
|---:|---:|---:|---:|---:|
| 30 | 119.2 ± 13.7 | 57.9 ± 2.9 | 2.73 ± 0.25 | 193 ± 16 |
| 60 | 133.9 ± 13.4 | 59.2 ± 2.1 | 2.93 ± 0.14 | 315 ± 13 |
| 120 | 150.2 ± 8.0 | 64.6 ± 2.6 | 3.87 ± 0.29 | 1046 ± 215 |
| 180 | 175.3 ± 7.6 | 75.7 ± 3.0 | 4.33 ± 0.40 | 2607 ± 395 |

![E2](experimentos/e2.svg)

De 30 a 180 agentes el tiempo medio cambia +17.8 [+13.6; +22.0] s.

## E3. ¿Sirve el costo de congestión en A*? (120 agentes)

| Variante | Evacuados | Incapacitados | Tiempo total (s) | Tiempo medio (s) | Diferencia pareada en tiempo medio (s) |
|---|---:|---:|---:|---:|---:|
| 0.0 | 125.00 ± 0.00 | 0.00 ± 0.00 | 150.2 ± 5.5 | 66.7 ± 1.9 | referencia |
| 0.6 | 125.00 ± 0.00 | 0.00 ± 0.00 | 150.4 ± 5.6 | 66.6 ± 1.9 | -0.1 [-0.4; +0.1] |
| 1.5 | 125.00 ± 0.00 | 0.00 ± 0.00 | 149.3 ± 5.5 | 66.6 ± 1.9 | -0.1 [-0.3; +0.2] |

`*` el IC 95 % excluye el cero. **Resultado nulo:** en este edificio y con esta densidad el costo dinámico no acorta la evacuación. Una explicación posible, no comprobada, es que la otra escalera queda demasiado lejos para compensar la cola. Se conserva porque no empeora los tiempos, pero no afirmamos que mejore.

## E4. ¿Cuánto cuesta perder una escalera? (sismo sin escombros)

| Variante | Evacuados | Incapacitados | Tiempo total (s) | Tiempo medio (s) | Diferencia pareada en tiempo total (s) |
|---|---:|---:|---:|---:|---:|
| ninguna | 65.00 ± 0.00 | 0.00 ± 0.00 | 142.2 ± 7.1 | 73.7 ± 1.5 | referencia |
| principal | 65.00 ± 0.00 | 0.00 ± 0.00 | 180.3 ± 8.6 | 88.4 ± 2.3 | +38.1 [+27.9; +48.3] * |
| posterior | 65.00 ± 0.00 | 0.00 ± 0.00 | 176.9 ± 11.5 | 85.9 ± 2.2 | +34.7 [+23.9; +45.4] * |

`*` el IC 95 % excluye el cero. Todos evacúan aunque falte una escalera, pero tardan bastante más.

![E4](experimentos/e4.svg)

## E5. Velocidad del humo (m/s)

| Variante | Evacuados | Incapacitados | Tiempo total (s) | Tiempo medio (s) | Diferencia pareada en tiempo medio (s) |
|---|---:|---:|---:|---:|---:|
| 0.20 | 62.93 ± 0.47 | 0.43 ± 0.23 | 138.4 ± 10.1 | 60.1 ± 1.4 | referencia |
| 0.35 | 62.90 ± 0.45 | 0.80 ± 0.38 | 150.6 ± 11.2 | 61.4 ± 1.6 | +1.3 [+0.9; +1.6] * |
| 0.70 | 62.97 ± 0.45 | 1.20 ± 0.42 | 157.1 ± 11.7 | 63.4 ± 1.6 | +3.3 [+2.9; +3.7] * |

`*` el IC 95 % excluye el cero. El humo rápido frena la marcha y aumenta los incapacitados.

## E6. Validación numérica: paso de integración (s)

| Variante | Evacuados | Incapacitados | Tiempo total (s) | Tiempo medio (s) | Diferencia pareada en tiempo medio (s) |
|---|---:|---:|---:|---:|---:|
| 0.01 | 65.00 ± 0.00 | 0.00 ± 0.00 | 133.9 ± 12.9 | 59.0 ± 2.1 | referencia |
| 0.02 | 65.00 ± 0.00 | 0.00 ± 0.00 | 133.9 ± 13.4 | 59.2 ± 2.1 | +0.1 [-0.1; +0.3] |
| 0.04 | 65.00 ± 0.00 | 0.00 ± 0.00 | 134.6 ± 12.5 | 59.1 ± 2.1 | +0.1 [-0.2; +0.4] |

`*` el IC 95 % excluye el cero. Reducir el paso a la mitad no debe cambiar el resultado si el integrador ha convergido. Se usa 0,02 s.

## E7. A* frente a Dijkstra

60 consultas (cada ambiente a su salida más cercana y pares de ambientes). A* expande el **53 %** de los nodos de Dijkstra (mediana) y tarda el 59 %. La diferencia máxima de costo es 0.000: ambos dan el mismo óptimo, como se espera de una heurística admisible.

## E8. Reproducibilidad

15 pares de corridas con la misma semilla: diferencia máxima de tiempos de evacuación por agente = **0 s** (mismo equipo y binario).

## E9. Sincronía labial

Correlación entre la apertura de la boca y la envolvente del audio (6 frases). El desfase es el desplazamiento que maximiza la correlación, en pasos de 10 ms.

| Modo | Correlación sin desplazar | Correlación máxima | Desfase medio absoluto (ms) |
|---|---:|---:|---:|
| apagada | 0 (boca inmóvil) | no aplica | no aplica |
| por_letra | 0.09 | 0.25 | 73 |
| por_fonema | 0.45 | 0.48 | 12 |

Es el desfase de la pista respecto del audio sintetizado. La reproducción añade la latencia del dispositivo (unos 60 ms estimados), que el motor resta. No se midió con cámara.

## E10. Rendimiento (sin vsync)

| Condición | Media (ms) | p95 (ms) | FPS |
|---|---:|---:|---:|
| reposo | 20.3 | 29.4 | 49 |
| habla_joserh | 20.5 | 29.5 | 49 |
| reposo_2 | 20.5 | 29.6 | 49 |
| habla_joaquin | 20.6 | 29.8 | 48 |
| reposo_3 | 20.5 | 29.6 | 49 |
| whisper | 24.1 | 34.1 | 42 |

Medido con Whisper a 4 hilos; después volvió a 8 (ver E11). Otra corrida en batería, con la GPU a 400 MHz y otro programa pesado abierto, dio unos 4 FPS (230 ms por fotograma): **la sustentación debe hacerse con el cargador y sin otros programas.**

## E11. Voz

- **Intérprete con texto** (sin audio): 55 frases del corpus, 100 % de intención y 0 aceptaciones indebidas. El corpus se usó para desarrollar las reglas, así que **no mide generalización**.
- **Cadena con audio:** piloto con una voz sintética de espeak-ng y 55 frases. Whisper entiende mal esa voz y **este resultado no sustituye a los tres hablantes** que exige el enunciado.

| Configuración de Whisper (voz sintética grave, sin ruido) | Intención correcta | Rechazo correcto | Aceptaciones indebidas |
|---|---:|---:|---:|
| actual (contexto recortado, voraz) | 60 % | 100 % | 0 |
| contexto >= 512 | 69 % | 90 % | 1 |
| búsqueda en haz de 5 | 67 % | 100 % | 0 |

Son diferencias de 4 o 5 frases sobre 55; no se cambia la configuración hasta tener voces reales.

Con 4 hilos en lugar de 8 la transcripción pasó de 2,3 a 3,2 s (12 frases, dos pasadas intercaladas, con otros programas abiertos: solo vale la comparación relativa). Por eso se volvió a 8 hilos, con prioridad baja.

## Limitaciones

- La geometría es una reconstrucción a partir de fotografías: hay 1 de 26 cotas medida por el equipo (alto de puerta) y 13 estimadas sobre fotos, mapa o deducción (`docs/campo/COTAS.md`). El ancho del modelo (22 m) coincide con el mapa (22,3 ± 1 m), pero el largo (86 m) supera en unos 16 m al del mapa (69,6 ± 1 m; Google Maps y Google Earth). No se determinó si el modelo está estirado o si la línea medida excluye un hall; las distancias de evacuación a lo largo del pasillo pueden estar sobrestimadas hasta un 24 %, y los vanos dobles del modelo son más anchos que lo estimado por foto, lo que actúa en sentido contrario. Los tiempos describen el modelo, no un simulacro real.
- Parámetros de velocidad y premovimiento tomados de literatura o supuestos; no se calibraron con personas del pabellón.
- `densidad_max` se cuenta en celdas enteras, por lo que es gruesa.
- Faltan tres hablantes reales con ruido y la latencia de fin de habla a acción en condiciones reales.
