# Guion de grabación — Joaquin Charcape

Tiempo total: unos 15 minutos. Antes de empezar, firma el consentimiento (ver `docs/GUIONES_VOZ.md`).

> **Todo ocurre en el simulador.** Las frases son órdenes para el gemelo digital (el modelo 3D del pabellón), no instrucciones para hacer algo en la facultad: «Bloquea la escalera posterior» la bloquea en el modelo 3D y los avatares buscan otra ruta. No hay que ir a la facultad: puedes grabar en tu casa.

Hablas como **operador del simulador**: le das órdenes a los avatares de tus compañeros. Tu guion nunca te nombra a ti: donde la frase original decía tu nombre, ya va el de otro integrante.

Reglas para todos los bloques:

- Un archivo por frase, con medio segundo de silencio antes y después.
- Si te equivocas, vuelve a grabar **esa** frase con el mismo nombre (se sobrescribe).
- Voz normal, a 30–50 cm del micrófono. No leas como robot: di la frase como se la dirías a alguien.
- El orden está barajado a propósito: sigue la tabla de arriba abajo, pero el **nombre del archivo** es el de la columna «Archivo».

## Bloque A — Guion fijo (30 frases, lugar silencioso)

Carpeta: `data/voz/joaquin/`. Archivos `N.wav`.

| Archivo | Lee exactamente esto | Nota |
|---|---|---|
| `27.wav` | Cierra la salida del hall izquierdo |  |
| `45.wav` | Pedro ve al laboratorio C | Debe RECHAZARSE: «Pedro» no es integrante del equipo (prueba de nombre desconocido). |
| `43.wav` | Joserh ve al incendio | Debe RECHAZARSE: no se envía a nadie hacia el fuego. |
| `47.wav` | Hazme un sándwich | Debe RECHAZARSE: no es una orden del simulador. |
| `24.wav` | Joserh evacúa por la salida del hall izquierdo |  |
| `53.wav` | Detente, cancela la orden anterior y dime tu posición actual | Orden compuesta del enunciado (9.4 / prueba final). |
| `36.wav` | ¿Cuántas personas faltan evacuar? |  |
| `51.wav` | Acompaña al avatar más alejado de la salida y explica por qué elegiste esa ruta | Orden compuesta del enunciado (9.4 / prueba final). |
| `15.wav` | Revisa la sala de profesores |  |
| `35.wav` | ¿Cuál es el estado de la evacuación? |  |
| `10.wav` | Jean sigue a Joserh |  |
| `31.wav` | Enciende las luces de emergencia |  |
| `32.wav` | Apaga las luces |  |
| `39.wav` | Compara las rutas a la salida principal y a la salida del hall izquierdo |  |
| `50.wav` | Simula un incendio cerca de la escalera y dime cuántos agentes no pueden evacuar | Orden compuesta del enunciado (9.4 / prueba final). |
| `22.wav` | Evacúen todos |  |
| `30.wav` | Bloquea el laboratorio C | Debe RECHAZARSE: hay personas dentro del laboratorio C. |
| `11.wav` | Arnold acompaña a Alex |  |
| `8.wav` | Todos quietos |  |
| `44.wav` | Manda a todos al aula de física | Debe PEDIR ACLARACIÓN: hay aula de física en el piso 1 y en el 2. |
| `41.wav` | ¿Cuál salida está más cerca? |  |
| `52.wav` | Apaga las luces principales, activa las de emergencia y compara la visibilidad | Orden compuesta del enunciado (9.4 / prueba final). |
| `0.wav` | Joserh ve al laboratorio C |  |
| `26.wav` | Bloquea la escalera posterior |  |
| `19.wav` | Localiza a Alex |  |
| `18.wav` | ¿Dónde está Jean? |  |
| `6.wav` | Joserh detente |  |
| `14.wav` | Inspecciona el laboratorio A |  |
| `49.wav` | Dirígete al laboratorio, verifica si la salida está bloqueada y busca una ruta alternativa | Orden compuesta del enunciado (9.4 / prueba final). |
| `2.wav` | Alex camina hasta la dirección de escuela |  |

## Bloque B — Con tus propias palabras (6 consignas, lugar silencioso)

Misma carpeta: `data/voz/joaquin/`. Archivos `L0.wav`, `L1.wav`, ... (con la letra L).

**No leas la consigna.** Léela en silencio, piensa cómo lo pedirías tú y dilo de una vez. No copies las frases del bloque A ni te pongas de acuerdo con los demás: lo que se mide es si el sistema entiende frases que nadie le enseñó.

| Archivo | Consigna (no leer en voz alta) |
|---|---|
| `L7.wav` | Pide que se enciendan las luces de emergencia. |
| `L5.wav` | Ordena que todas las personas salgan del edificio. |
| `L11.wav` | Pide algo que no tenga nada que ver con el simulador, por ejemplo que ponga música (debe rechazarse). |
| `L3.wav` | Pide que alguien revise el laboratorio C. |
| `L9.wav` | Pregunta qué salida conviene más: la principal o la posterior. |
| `L0.wav` | Pide que Alex vaya a la sala de profesores. |

## Bloque C — Ruido real (5 frases, lugar ruidoso)

Carpeta **distinta**: `data/voz/joaquin_ruido/`. Mismos números que en el bloque A.

Ve a un lugar con ruido de verdad (cafetería, pasillo con gente, calle, ventilador o música de fondo) y graba otra vez estas frases. Anota el lugar en el `info.txt` de esa carpeta.

| Archivo | Lee exactamente esto |
|---|---|
| `0.wav` | Joserh ve al laboratorio C |
| `22.wav` | Evacúen todos |
| `31.wav` | Enciende las luces de emergencia |
| `35.wav` | ¿Cuál es el estado de la evacuación? |
| `45.wav` | Pedro ve al laboratorio C |

## Bloque D — Prueba en vivo en el simulador (5 órdenes, sin archivos)

Abre el simulador (`./run.sh`), pulsa **F3** (consola de voz), elige tu avatar en el selector y, en la pestaña **Privacidad**, marca «Autorizo usar el microfono». Mantén pulsada **Z** mientras dices cada orden y suéltala al terminar. La consola registra sola la transcripción, la intención, el resultado y la **latencia de fin de habla a acción** en `logs/voz/interacciones_<fecha>.csv`.

1. Dirígete al laboratorio, verifica si la salida está bloqueada y busca una ruta alternativa
2. Simula un incendio cerca de la escalera y dime cuántos agentes no pueden evacuar
3. Acompaña al avatar más alejado de la salida y explica por qué elegiste esa ruta
4. Apaga las luces principales, activa las de emergencia y compara la visibilidad
5. Detente, cancela la orden anterior y dime tu posición actual

### Instalaciones actuales

Prueba también estas órdenes en vivo. Conserva la numeración de las grabaciones anteriores.

| N.º | Orden |
|---|---|
| 55 | Joserh, ve al laboratorio B |
| 56 | Jean, camina hasta Info 2 |
| 57 | Alex, dirígete al aula Info 3 |
| 58 | Alex, ve al aula Info 5 |
| 59 | Arnold, ve a Dirección de Escuela |
| 60 | Joserh, ve a la escalera principal |
| 61 | Alex, ve a las escaleras |
| 62 | Jean, sube al tercer piso |
| 63 | Arnold, baja al segundo piso |

Después, para comparar la sincronía labial (9.3): en la pestaña **Labios** elige cada modo, **Sin sincronia**, **Basica** y **Visemas del sintetizador**, y en cada uno pulsa «Repetir respuesta (R)». Anota en `info.txt` cuál se ve mejor y si notas la boca adelantada o atrasada respecto al audio.

## Ficha del hablante

Crea un archivo `info.txt` en la misma carpeta que tus audios, con estas líneas (se copia al informe):

```
hablante: <nombre>
consentimiento firmado: si
microfono: <celular modelo X / audífonos / micrófono de la laptop>
lugar bloque A y B: <cuarto silencioso, dirección aproximada no hace falta>
lugar bloque C: <cafetería / pasillo con gente / calle / ventilador>
fecha: <dd/mm/2026>
```

Desde el celular: graba en cualquier formato y convierte con `tools/voz/convertir.sh <carpeta> joaquin` (bloques A y B) y `tools/voz/convertir.sh <carpeta> joaquin_ruido` (bloque C).
