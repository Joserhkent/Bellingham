# Entrega de grafiK

Gemelo digital del pabellón de Informática de la Universidad Nacional de Trujillo. Proyecto de Computación Gráfica, ciclo 2026. Docente José Luis Peralta Luján.

## Ejecutar en Windows

Extraer el ZIP completo. Abrir `grafiK.exe` desde la carpeta extraída. El equipo necesita OpenGL 3.3 y un procesador x86-64 con AVX2. La voz local requiere el modelo que está en `models/whisper/` y los datos de eSpeak NG de `external/espeak-ng-data/`. No hace falta una cuenta para el modo local. La compilación desde cero y las dependencias se explican en [EJECUTAR.md](EJECUTAR.md).

## Sustentación en vivo

1. **F4** abre el panel del docente. Cargar Incendio, Sismo o Congestión y elegir un foco con «Incendio aquí» o «Sismo aquí». Hacer clic sobre un piso transitable.
2. Pulsar «Obstáculo» y seleccionar un pasillo. Usar «Mover obstáculo» para desplazarlo y **G** para ver la malla y las rutas. Comparar salidas, agentes evacuados, tiempos y replanificaciones en el panel.
3. **F3** abre la consola de voz. Activar el micrófono y seleccionar el avatar. Ejemplo «Se ha producido un incendio en el acceso principal. Identifica a las personas en mayor riesgo, calcula rutas alternativas y explica tu decisión». Mostrar transcripción, intención, resultado del motor y respuesta. La caja de texto permite ensayar el mismo comando si falla el micrófono.
4. Repetir la respuesta con los visemas activados y desactivados. Mostrar el estado sin conexión y pedir una segunda orden. Restaurar el escenario antes de repetir una comparación.
5. **F2** abre el inspector gráfico. Seleccionar un punto de la geometría, cambiar de proyección y modificar el plano cercano. Identificar la matriz del modelo, el punto de clip, la división por w y el triángulo seleccionado. **F1** abre la ayuda.

El video adjunto recorre los laboratorios y muestra cómo autorizar el micrófono y mantener Z. Una orden de audio de prueba pasa por Whisper y enciende las luces de emergencia. La demostración con micrófono real queda para la sustentación.

## Reproducir evidencias

Desde la raíz y con la compilación disponible:

```powershell
ctest --test-dir build-win -C Release --output-on-failure
.\build-win\run_experiments.exe 3 60 results/entrega
.\build-win\voice_eval.exe --require-real --real data/voz --output results/voz_real
.\grafiK.exe --capture-frames results/video
```

Con un generador multi-configuración, los ejecutables de herramientas pueden quedar en `build-win/Release/`. El recorrido guarda imágenes y fotogramas JPEG a 12 FPS en una carpeta nueva o vacía. El protocolo de evaluación y los índices de audio están en [GUIONES_VOZ.md](GUIONES_VOZ.md). Guardar los audios y consentimientos fuera del ZIP académico salvo permiso expreso.

## Evidencia por requisito

| Requisito | Evidencia |
|---|---|
| Reconstrucción y cotas | `assets/models/pabellon_informatica_p3.obj`, [cotas de campo](campo/COTAS.md), fotos y archivos de Blender inventariados en [recursos](RECURSOS_Y_APORTES.md). |
| Pipeline y animación | Panel F2, pruebas de pipeline, ray casting, BVH, esqueleto y pose. |
| Luces y sombreado | Phong y Blinn-Phong con tres tipos de luz, apagón y alumbrado de emergencia. Shaders GLSL en `shaders/`. |
| Simulación | Panel F4, A* sobre la malla vigente y resultados por semilla en el directorio de experimentos de esta entrega. |
| Conversación y laboratorio de voz | Consola F3, [documentación](VOZ.md) y [servicios](SERVICIOS.md). Las pruebas sintéticas y el texto se documentan con alcance propio. |
| Aportes y uso de IA | [Recursos y aportes](RECURSOS_Y_APORTES.md), [bitácora de IA](BITACORA_IA.md) y confirmaciones de los integrantes. |


Para el modelo actualizado de los pisos 1 y 2, las puertas y el recorrido de voz, consulta [Laboratorios de Física](PISOS_FISICA.md). En el video se muestra cómo habilitar el micrófono y mantener Z. La orden del ejemplo entra a Whisper como audio de prueba.

Para la demostración de obstáculos en vivo, el uso del micrófono y las bibliotecas, consulta [Guía de sustentación](SUSTENTACION.md).
