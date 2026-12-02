# Laboratorios de Física en los pisos 1 y 2

El proyecto contiene ocho laboratorios y dos aulas en cada uno de los dos pisos de Física. Se conservó la distribución del pasillo y los límites de los ambientes disponibles en el modelo. Las fotos corresponden al primer piso y al segundo, en ese orden, y sirven como referencia visual del pasillo. La ubicación del mobiliario y las divisiones son una propuesta de modelado adaptada a esos límites.

Los bancos usan el módulo del Lab C de 1,05 × 0,64 m, con tablero a 0,76 m. Los vanos de 1,50 m y las hojas de 2,55 m siguen la misma referencia. Los pasillos entre bancos se mantienen libres y el tramo junto a las puertas conecta las hileras con el pasillo principal. Los límites de fabricación se encuentran en `tools/nav/amoblar_fisica.py`.

## Navegación y puertas

El mismo generador sincroniza el OBJ de la escena, los colisionadores, las puertas, los metadatos de cada ambiente y las celdas transitables. La malla comprueba que se llega a una salida desde el interior de cada ambiente. Al bloquear un vano, A* deja de usar sus aristas. Los planos reservan el espacio que ocupan las hojas abiertas y las rutas rodean sus puntas. El simulador permite el deslizamiento junto a la hoja cuando un agente llega al borde. La colisión de la hoja gira con el dibujo mientras se abre o se cierra. El barrido de la hoja se evalúa contra los ocupantes y el controlador prueba el tramo de movimiento para evitar atravesarla.

Para abrir manualmente una puerta, acércate al vano y pulsa **E**. Usa **1** y **2** para ir a cada piso en el visor. **F4** permite activar el simulacro y **G** muestra las rutas.

## Demostración de voz

1. Abre **F3** y elige un avatar.
2. Abre **Privacidad** y autoriza el micrófono.
3. Mantén **Z** mientras hablas y suelta para enviar. También puedes mantener pulsado el botón de la consola.
4. Revisa la transcripción y el resultado del motor. Escucha la respuesta del avatar.

La demostración usa la frase 31 de las hojas de Alex y Joaquin. Se oye una orden de prueba que pasa por Whisper antes de encender las luces de emergencia. En la consola aparece como «Audio de prueba». La grabación del video deja el micrófono desactivado.

El equipo confirmó que Arnold Vasquez, Alex Velasquez y Joaquin Charcape grabaron las frases asignadas con sus propias voces. Las hojas compartidas identifican las frases y los números de archivo. La asociación entre las grabaciones, el modelo ajustado que refiere el equipo y una evaluación por hablante queda pendiente de verificar con los WAV o el registro de entrenamiento. Los modelos Whisper comprobados en esta copia coinciden con las versiones publicadas.

## Resultados de verificación

Evacuados a 420 s con semilla 42: incendio 59/65, sismo 63/65 y congestión 182/185. Con puertas físicas activas evacuaron 39/40, incluidos 5/5 avatares principales y 24/25 ocupantes de Física. 14 de 15 pruebas aprobadas. La prueba de holgura aún registra solapes entre agentes.
