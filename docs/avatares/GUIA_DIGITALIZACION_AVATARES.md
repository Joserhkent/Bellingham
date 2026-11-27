# PROTOCOLO Y GUÍA TÉCNICA: DIGITALIZACIÓN DE AVATARES DE LOS INTEGRANTES

**Proyecto:** Gemelo Digital Inteligente del Pabellón de Informática - Universidad Nacional de Trujillo  
**Curso:** Computación Gráfica (2026)  
**Profesor:** Ing. José Luis Peralta Luján  
**Equipo de Desarrollo:**
1. Joserh Kent (Líder)
2. Jean Pierre
3. Joaquin Charcape
4. Alex Velasquez
5. Arnold Vasquez

---

## 1. Protocolo de Privacidad, Consentimiento Informado y Reglas Éticas

> [!CAUTION]
> **REGLA ESTRICTA DE PRIVACIDAD BIOMÉTRICA:**
> De acuerdo con las instrucciones de la cátedra y las directrices del proyecto:
> - **NO SE DEBE PROCESAR NINGUNA FOTOGRAFÍA** hasta que el usuario (líder del equipo) confirme por escrito que el consentimiento informado de ese integrante está debidamente firmado.
> - Los datos biométricos crudos y fotografías de alta resolución están estrictamente protegidos y excluidos del repositorio público mediante `.gitignore`.
> - Se permite el uso de mallas estilizadas de baja/media carga poligonal con vestimenta institucional y texturizado fotográfico proyectado.

### Texto de consentimiento (firma cada integrante antes de entregar fotos)

> Autorizo que mis fotografías se usen para crear mi avatar 3D en el proyecto de Computación Gráfica 2026. Las
> fotos originales se guardan solo en la computadora del equipo (`data/avatares/`, excluido del repositorio), no se
> publican y se borran al terminar el curso o cuando lo pida. El avatar resultante puede mostrarse en la
> sustentación y en el video del proyecto.
>
> Nombre, fecha y firma.

### Rutas Protegidas en `.gitignore`
Se confirmó y verificó que las siguientes rutas están excluidas del control de versiones:
```gitignore
# Fotos privadas de integrantes y texturas faciales con datos biométricos
assets/textures/faces/
assets/photos/
assets/photos/avatares/
data/avatares/
docs/avatares/raw/
```

---

## 2. Especificación de Captura Fotográfica por Integrante

Cada uno de los 5 integrantes debe proporcionar un conjunto estandarizado de 4 tomas fotográficas con iluminación uniforme y difusa (evitando sombras duras en el rostro):

| Archivo | Tipo de Toma | Descripción y Ángulo | Ubicación en Disco |
|:---|:---|:---|:---|
| `<nombre>_frente.jpg` | Rostro Frontal | Mirada al frente, expresión neutra, boca cerrada, cabello despejando frente y orejas. | `assets/textures/faces/` |
| `<nombre>_izq.jpg` | Perfil Izquierdo | Ángulo exacto a $90^\circ$ perpendicular al plano sagital izquierdo. | `assets/textures/faces/` |
| `<nombre>_der.jpg` | Perfil Derecho | Ángulo exacto a $90^\circ$ perpendicular al plano sagital derecho. | `assets/textures/faces/` |
| `<nombre>_cuerpo.jpg` | Cuerpo Completo | Pose en "A" o "T" (pies separados al ancho de hombros, brazos a $45^\circ$), vestimenta visible. | `assets/photos/avatares/` |

**Nomenclatura Oficial:**
- `joserh_frente.jpg`, `joserh_izq.jpg`, `joserh_der.jpg`, `joserh_cuerpo.jpg`
- `jean_frente.jpg`, `jean_izq.jpg`, `jean_der.jpg`, `jean_cuerpo.jpg`
- `joaquin_frente.jpg`, `joaquin_izq.jpg`, `joaquin_der.jpg`, `joaquin_cuerpo.jpg`
- `alex_frente.jpg`, `alex_izq.jpg`, `alex_der.jpg`, `alex_cuerpo.jpg`
- `arnold_frente.jpg`, `arnold_izq.jpg`, `arnold_der.jpg`, `arnold_cuerpo.jpg`

---

## 3. Pipeline de Reconstrucción 3D y Texturizado

```mermaid
flowchart LR
    A["1. Captura Fotográfica (4 vistas)"] --> B["2. Malla Base y Retopología"]
    B --> C["3. Despliegue UV en Plano"]
    C --> D["4. Proyección Tri-Planar de Textura"]
    D --> E["5. Rigging (22-23 Huesos)"]
    E --> F["6. Integración en Motor OpenGL"]
```

### 3.1. Reconstrucción de la Malla y Retopología
1. **Modelado / Escaneo:** Se utiliza la herramienta procedural o fotogramétrica de Blender para ajustar las proporciones anatómicas individuales (altura, ancho de hombros, longitud de extremidades).
2. **Optimización Poligonal:** La cabeza y rostro cuentan con aproximadamente 400 a 800 polígonos con loops limpios alrededor de los ojos, boca y mandíbula para permitir deformaciones por visemas. El cuerpo completo optimizado se mantiene entre 2,500 y 3,200 triángulos, garantizando 60+ FPS sostenidos con 5 avatares simultáneos.

### 3.2. Despliegue de Coordenadas UV
- La cabeza se despliega con costuras (*seams*) estratégicamente ubicadas detrás de las orejas y en la parte posterior del cuello (nuca), de modo que la proyección facial frontal sea continua y libre de distorsiones.
- El atlas de textura facial se dimensiona a $1024 \times 1024$ o $2048 \times 2048$ píxeles.

### 3.3. Texturizado Tri-Planar con las 3 Vistas
El mapeo de la cabeza combina las 3 fotografías mediante pesos de mezcla basados en la normal de la superficie en espacio de cabeza $\mathbf{n}_{\text{local}}$:
- **Vista Frontal:** Asignada a vértices con $\mathbf{n}_{\text{local}} \cdot (0, 0, 1) > 0.5$.
- **Vista Izquierda:** Asignada a vértices con $\mathbf{n}_{\text{local}} \cdot (1, 0, 0) > 0.5$.
- **Vista Derecha:** Asignada a vértices con $\mathbf{n}_{\text{local}} \cdot (-1, 0, 0) > 0.5$.
- En las zonas de transición (pómulos y sienes), se aplica un difuminado lineal (*feathering / blend*) para eliminar bordes visibles.

---

## 4. Vinculación al Esqueleto (Rigging) y Asignación de Pesos

La malla reconstruida de cada integrante se vincula al esqueleto jerárquico estándar (22 huesos en los avatares provisionales y 23 en los GLB actuales del equipo, siempre con `Jaw`) definido en [AnimData.h](../../src/anim/AnimData.h):

1. **Articulación de Cabeza (`Head`, ID 4):** Controla el cráneo, ojos, orejas y cabello.
2. **Articulación de Mandíbula (`Jaw`, ID 21):** Controla el labio inferior, barbilla y apertura bucal para sincronización de visemas.
3. **Tronco y Extremidades (IDs 0–20):** Se asignan pesos suaves con gradientes de transición en hombros, codos, rodillas y cadera implementados mediante `HumanoidRig::skinHumanoidVertices()`.

Cada vértice almacena estrictamente 4 índices de hueso en `aBoneIds` (`location = 6`) y 4 pesos normalizados $\sum w_i = 1.0$ en `aWeights` (`location = 7`), listos para el pipeline de deformación en GPU en OpenGL 3.3 Core.
