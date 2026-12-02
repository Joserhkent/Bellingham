# Procedencia, autorizaciones y contribución individual

## Recursos 3D y material de campo

| Recurso | Procedencia documentada | Evidencia y estado |
|---|---|---|
| Pabellón de Informática UNT | Reconstrucción en Blender a partir de fotografías del equipo y actualización con cotas del piso 3. | `assets/models/pabellon_informatica_p3.obj`, `assets/models/Facultad_UNT.blend`, `docs/campo/cotas.csv` y vistas históricas en `docs/campo/reconstruccion_unt/`. La bitácora registra 36 de 37 cotas como medidas, varias transcritas desde el modelo. Adjuntar cuaderno de campo y autorización institucional cuando el equipo los aporte. |
| Texturas arquitectónicas | Rótulos, materiales y detalles del modelo. Algunas texturas son recortes fotográficos del edificio identificados por nombre, y otras son generadas en el motor. | `assets/models/`, archivos MTL y `src/core/TextureGenerator.cpp`. Falta confirmar titularidad y permiso de distribución de las fotografías o texturas cuyo autor no consta. |
| Cinco avatares | Modelos individualizados entregados al repositorio e integrados como glTF. | `assets/avatars/*_real.glb` y manifiestos por integrante, con rig, clips, UV y visemas. Faltan actas individuales de captura y consentimientos verificables. |
| Clips de animación | Los manifiestos consignan captura de movimiento de Adobe Mixamo y retargeting por el script del equipo. | `tools/avatares_mpfb/retarget_mixamo.py` y manifiestos GLB. El equipo debe confirmar el alcance de distribución de los recursos derivados antes de publicarlos. |
| Bibliotecas y modelos de voz | Licencias y propósito por dependencia en [DEPENDENCIAS.md](DEPENDENCIAS.md) y [SERVICIOS.md](SERVICIOS.md). | Cada dependencia conserva sus avisos de autoría correspondientes. El respaldo de voz humana se conserva con acceso restringido. |

## Evidencia de aporte técnico

El historial Git acredita entregas registradas con las siguientes identidades. Los aportes de captura, trabajo de campo, validación oral y preparación fuera del repositorio se acreditan con las declaraciones y evidencias de sus autores.

| Integrante | Evidencia disponible |
|---|---|
| Joserh Kent | Historial `JoserhKent`. Auditoría de motor, voz y rutas `16c2a85`, modularización `fb7e740`, experimentos `eb62ddc` y ajustes de simulación `9190f08`. |
| Jean Pierre | Historial `Jean`. Actualización de escenario, avatares y navegación en `caf870d`. Confirmar autoría de los entregables de campo y de modelado. |
| Joaquin Charcape | Avatar y manifiesto individual en `assets/avatars/`. Falta confirmar aportes técnicos específicos y adjuntar evidencia. |
| Alex Velasquez | Avatar y manifiesto individual en `assets/avatars/`. Falta confirmar aportes técnicos específicos y adjuntar evidencia. |
| Arnold Vasquez | Avatar y manifiesto individual en `assets/avatars/`. Falta confirmar aportes técnicos específicos y adjuntar evidencia. |

Para completar cada registro individual, indicar actividad propia, archivos o commits, alcance verificable, resultado observado y ayudas de IA utilizadas. Para acreditar digitalización, anexar captura autorizada, capturas de malla y UV, limpieza o retopología, texturas, rig, exportación y una comprobación dentro del motor. Consignar fecha y autorización del participante.


## Fuentes de licencias de terceros

- Adobe indica que Mixamo admite el uso sin regalías de personajes y animaciones dentro de proyectos personales, comerciales y sin fines de lucro. [Preguntas frecuentes de Mixamo](https://helpx.adobe.com/creative-cloud/faq/mixamo-faq.html).
- OpenAI publica bajo licencia MIT el código y los pesos de Whisper. El repositorio usa la variante Small cuantizada de whisper.cpp. [Whisper de OpenAI](https://github.com/openai/whisper#license).
