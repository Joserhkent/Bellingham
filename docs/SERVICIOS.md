# Política de Servicios y Privacidad de Datos: Gemelo Digital Inteligente

**Proyecto:** Gemelo Digital Inteligente para Simulación y Evacuación de Emergencia  
**Institución:** Universidad Nacional de Trujillo - Escuela de Informática (2026)  
**Equipo:** Joserh Kent (Líder), Jean Pierre, Joaquin Charcape, Alex Velasquez, Arnold Vasquez

---

## 1. Principio Fundamental: Arquitectura Local Offline-First

El gemelo digital ha sido concebido desde sus cimientos como un sistema **completamente autónomo y ejecutable fuera de línea (*Offline-First*)**:
1. **Motor Gráfico y Simulación:** La totalidad del motor de renderizado OpenGL 3.3 Core, el pipeline matemático, las estructuras espaciales BVH, el grafo de navegación A\* y la simulación de avatares se ejecutan de manera 100% local en la CPU y GPU del equipo anfitrión.
2. **Cero Dependencia de Red para Ejecución Básica:** La aplicación no requiere conexión a Internet para compilarse, inicializarse, renderizar el entorno tridimensional ni ejecutar los simulacros de evacuación.
3. **Cero Telemetría y Cero Fuga de Datos (*Zero Data Leakage*):** El motor no incluye librerías de analítica remota, telemetría oculta ni reportes de métricas hacia servidores de terceros.

---

## 2. Política de Privacidad y Tratamiento de Datos Sensibles

En cumplimiento de las directrices éticas y normativas del proyecto:
- **Datos Biométricos y Multimedia:** Fotografías reales del entorno, capturas de rostros, grabaciones de voz de los integrantes del equipo o transcripciones textuales privadas **NUNCA** se almacenan en el repositorio público ni se envían a repositorios remotos.
- **Configuración de `.gitignore`:** El archivo de control de versiones ignora explícitamente:
  - Archivos de audio (`*.wav`, `*.mp3`, `*.ogg`, `*.m4a`).
  - Grabaciones de video (`*.mp4`, `*.avi`, `*.mkv`).
  - Archivos de claves y credenciales (`.env`, `*.key`, `*.pem`, `secrets.json`).
  - Datos de transcripción y cachés temporales de inferencia.
- **Consentimiento y Almacenamiento Mínimo:** Cualquier archivo de prueba utilizado para calibración de avatares se almacena en memoria volátil o rutas locales efímeras con opción de borrado inmediato.

---

## 3. Directrices para Integración de Servicios Externos (STT / TTS / LLM)

Para las fases posteriores de asistencia por voz e inteligencia conversacional:
1. **Credenciales en Variables de Entorno:** Ninguna API Key o secreto se codificará en duro (*hardcoded*) en el código fuente C++ o scripts de Python. El acceso a APIs de inferencia (p. ej. Google Gemini API) se realizará exclusivamente leyendo variables de entorno (`std::getenv("GEMINI_API_KEY")`).
2. **Protocolos Seguros (HTTPS / TLS 1.3):** Toda comunicación con proveedores de servicios de IA se canalizará a través de conexiones cifradas HTTPS con validación estricta de certificados TLS.
3. **Alternativa Local / Offline:** Se priorizará el soporte para modelos ligeros ejecutables localmente (p. ej. Whisper local en C/C++ vía whisper.cpp o Piper TTS) para garantizar que la sustentación del proyecto no dependa de la disponibilidad de la conexión a Internet en el aula de sustentación.
