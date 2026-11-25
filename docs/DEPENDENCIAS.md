# CONTROL Y JUSTIFICACIÓN DE DEPENDENCIAS EXTERNAS

Este documento registra todas las bibliotecas y dependencias externas utilizadas en el motor gráfico propio, junto con su versión, licencia y justificación técnica en estricto cumplimiento con los requisitos académicos del docente [Pendiente de confirmación] (no motores prehechos como Unity, Unreal o Godot).

---

## 1. Bibliotecas del Núcleo Gráfico (Activas)

### GLFW (Graphics Library Framework)
- **Versión:** 3.3 / 3.4
- **Licencia:** zlib/libpng (Altamente permisiva, compatible con proyectos académicos y comerciales).
- **Justificación:** Manejo multiplataforma de ventanas del sistema operativo, creación del contexto OpenGL 3.3 Core y captura de eventos de entrada (teclado, ratón con raw motion, rueda y pérdida de foco).
- **Procedencia:** Paquete del sistema Ubuntu (`libglfw3-dev`).

### GLAD (OpenGL Loader Generator)
- **Versión:** Glad 2 (OpenGL 3.3 Core Profile)
- **Licencia:** MIT / Public Domain.
- **Justificación:** Carga en tiempo de ejecución de las direcciones de punteros a funciones de la GPU para OpenGL 3.3 Core sin depender de encabezados obsoletos del sistema (`GL/gl.h`).
- **Procedencia:** Generado a través del servicio oficial del Khronos Group (`external/glad`).

### GLM (OpenGL Mathematics)
- **Versión:** 0.9.9+
- **Licencia:** MIT (The Happy Bunny License / Modified MIT).
- **Justificación:** Biblioteca matemática header-only que implementa tipos vectoriales (`vec2`, `vec3`, `vec4`), matriciales (`mat3`, `mat4`), transformaciones afines (`lookAt`, `perspective`, `ortho`, `rotate`, `scale`, `translate`) y operaciones geométricas con las mismas convenciones de GLSL.
- **Procedencia:** Paquete del sistema Ubuntu (`libglm-dev`).

### Assimp (Open Asset Import Library)
- **Versión:** 5.3+ / 6.0+
- **Licencia:** BSD 3-Clause.
- **Justificación:** Importación de modelos tridimensionales estándar de la industria (formatos OBJ/MTL, y a futuro FBX y glTF con jerarquías de nodos, mallas múltiples, normales y pesos de huesos para animación esquelética).
- **Procedencia:** Paquete del sistema Ubuntu (`libassimp-dev`).

### Dear ImGui
- **Versión:** 1.90+
- **Licencia:** MIT.
- **Justificación:** Interfaz gráfica inmediata (Immediate Mode GUI) para inspección técnica en tiempo real: visualización paso a paso de matrices del pipeline gráfico, depuración de selección por ray casting, control de parámetros de iluminación, sombras, grafos de navegación y métricas de simulación. Totalmente desacoplada del renderizador 3D.
- **Procedencia:** Paquete del sistema (`libimgui-dev`) con backends oficiales GLFW/OpenGL3 en `external/imgui`.

> [!NOTE] Confirmación de ImGui con Docente:
> Dear ImGui se utiliza estrictamente como herramienta de instrumentación técnica, telemetría y HUD de inspección para facilitar la defensa ante el docente (permitiendo ver las transformaciones matemáticas paso a paso y conmutar modos en vivo). Está completamente desacoplado del motor de renderizado 3D principal. En caso de que el docente solicite no utilizar GUI externa, el motor gráfico cuenta con atajos de teclado completos (WASD, Espacio, Ctrl, 1-5, F, R, G, B) y puede compilarse sin ImGui manteniendo el 100% de la funcionalidad de renderizado y simulación.

### stb_image & stb_image_write
- **Versión:** v2.28+
- **Licencia:** MIT / Public Domain (Sean Barrett).
- **Justificación:** `stb_image.h` permite decodificar imágenes JPG, PNG, TGA para texturas difusas y mapas especulares. `stb_image_write.h` permite capturar el framebuffer con `glReadPixels` y serializar capturas de pantalla reales en formato PNG para evidencia técnica y auditoría.
- **Procedencia:** Repositorio oficial single-file header stb (`external/` y sistema).

### Pandoc (Generación de Documentación y Guías Imprimibles)
- **Versión:** 3.1+ / 3.7+
- **Licencia:** GPL v2+.
- **Justificación:** Conversión automatizada de documentación técnica en Markdown a formatos de intercambio y kits imprimibles de campo (PDF/HTML) para el levantamiento métrico del pabellón de Informática UNT.
- **Procedencia:** Paquete del sistema Ubuntu (`pandoc`).

---

## 2. Bibliotecas Planificadas (Fases Posteriores)

### whisper.cpp (Fase 6: Voz y STT Local) — en uso (submódulo `external/whisper.cpp`)
- **Licencia:** MIT. (Vosk se evaluó y se descartó.)
- **Justificación:** Reconocimiento de voz local offline en español para recepción de comandos de evacuación sin requerir servicios en la nube ni latencia de red.

### eSpeak-NG (Fase 6: TTS Local) — en uso (`libespeak-ng`)
- **Licencia:** GPLv3. (Piper se evaluó y se descartó.)
- **Justificación:** Síntesis de voz local para respuestas auditivas del gemelo digital ante situaciones críticas.

### Blender (Herramienta de Modelado Paramétrico y Exportación Nativa)
- **Versión instalada:** Blender 5.2.1 LTS (`/usr/local/bin/blender`).
- **Licencia:** GNU GPL.
- **Justificación:** Herramienta de soporte procedural y validación para compilar el archivo nativo `pabellon_informatica_p3.blend` a partir de la geometría OBJ construida por el script de arquitectura paramétrica `tools/blender/build_environment.py`. Permite a los evaluadores inspeccionar la malla tridimensional directamente en Blender con materiales, normales y dimensiones físicas en metros.
