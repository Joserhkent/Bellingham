# CONTROL Y JUSTIFICACIÓN DE DEPENDENCIAS EXTERNAS

Este documento registra todas las bibliotecas y dependencias externas utilizadas en el motor gráfico propio, junto con su versión, licencia y justificación técnica en estricto cumplimiento con los requisitos académicos del profesor (no motores prehechos como Unity, Unreal o Godot).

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

### Vosk / whisper.cpp (Fase 6: Voz y STT Local)
- **Licencia:** Apache 2.0 (Vosk) / MIT (whisper.cpp).
- **Justificación:** Reconocimiento de voz local offline en español para recepción de comandos de evacuación sin requerir servicios en la nube ni latencia de red.

### Piper / eSpeak-NG (Fase 6: TTS Local)
- **Licencia:** MIT / GPLv3.
- **Justificación:** Síntesis de voz local para respuestas auditivas del gemelo digital ante situaciones críticas.

### Blender (Fase 3: Herramienta de Modelado Procedural)
- **Versión esperada:** 4.x
- **Licencia:** GNU GPL.
- **Justificación:** Generador procedural headless (`blender --background --python tools/blender/build_environment.py`) para construir el piso 3 y la losa estructural a partir de mediciones paramétricas en `data/entorno/medidas.json`.
