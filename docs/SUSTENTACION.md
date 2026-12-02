# Sustentación de grafiK

## Recorrido en vivo

1. Abre `grafiK.exe`. Usa **1, 2 y 3** para recorrer el pabellón. Usa **5–9** para seguir a Joserh, Jean, Joaquin, Alex y Arnold.
2. Abre **F4**, selecciona **Congestión** o **Sismo** y activa **G** para mostrar las rutas. Observa primero qué salida está utilizando el grupo.
3. En **F4**, selecciona **Piso del cubo**, pulsa **Colocar cubo** y haz clic en un punto libre por delante de una ruta. El cubo visible ocupa una caja con margen corporal en la navegación. Las rutas que lo alcanzan buscan otro recorrido. Si el cubo corta todas las alternativas de un agente, espera una ruta libre.
4. Usa **Mover cubo** para cambiar el punto bloqueado o **Quitar cubos** para retirarlo. Comprueba el contador de rutas recalculadas y el recorrido de los agentes.
5. Pulsa **F3**, elige el avatar y activa el micrófono en **Privacidad**. Mantén **Z**, di «Enciende las luces de emergencia» o «Dame un reporte de la situación» y suelta. Revisa la transcripción y la ejecución del comando. Mira la boca del avatar mientras se escucha la respuesta.
6. Usa **F2** para mostrar las matrices, el frustum o el triángulo que se selecciona con el rayo.

Las puertas consideran la posición de cada hoja durante el giro. Los actores rodean su huella abierta cuando el paso tiene holgura, y el modelo reserva las áreas de giro y espera en los desembarques al generar escombros. Durante la evacuación se conserva la alarma y los avisos de estado. El habla se activa mediante la consola de voz.

## Bibliotecas para explicar al docente

| Componente | Herramienta | Uso en el proyecto |
|---|---|---|
| Implementación | C++17 | Simulación, navegación, física de puertas, controles y coordinación de voz |
| Gráficos | OpenGL 3.3 y GLSL | Dibujo, materiales, iluminación, sombras, selección visual y deformación por GPU |
| Contexto y eventos | GLFW y GLAD | Ventana, teclado, ratón y acceso a funciones de OpenGL |
| Álgebra | GLM | Vectores, matrices, cámaras y transformaciones |
| Activos | Assimp y Blender | Importación de modelos, esqueletos y animaciones, y edición de la geometría |
| Interfaz | Dear ImGui | Panel del docente, inspector y consola de voz |
| Audio | miniaudio | Dispositivo de entrada y reproducción |
| Reconocimiento | whisper.cpp | Transcripción local de la orden |
| Síntesis | eSpeak NG | Voz hablada y tiempos de fonemas para animar la boca |

El video muestra el recorrido en los tres pisos, una orden de audio de prueba, las rutas antes y después de colocar un cubo y los cinco avatares. Para acreditar la fidelidad de cada avatar, el equipo mantiene la comparación con las capturas autorizadas de cada integrante.

## Resultados de esta versión

Evacuados a 420 s con semilla 42: incendio 59/65, sismo 63/65 y congestión 182/185. Con puertas físicas activas evacuaron 39/40, incluidos 5/5 avatares principales y 24/25 ocupantes de Física. 14 de 15 pruebas aprobadas. La prueba de holgura aún registra solapes entre agentes.
