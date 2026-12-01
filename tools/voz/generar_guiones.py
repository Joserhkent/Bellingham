#!/usr/bin/env python3
"""Genera los guiones de grabación a partir de tests/data/voice_corpus.json y tests/data/voice_libres.json.

Diseño del experimento (requisito 9.2: al menos tres hablantes, ruido diferenciado, matriz de confusión):

  Bloque A, guion fijo: TODOS los hablantes graban TODAS las frases del corpus. Con un diseño cruzado
           (hablante x frase) la diferencia entre hablantes no se confunde con la dificultad de las frases.
           voice_eval añade ruido sintético controlado (blanco 20 dB, murmullo 10 y 5 dB).
  Bloque B, formulación libre: cada hablante dice una consigna con sus propias palabras. Mide la
           generalización: el corpus del bloque A se escribió mientras se ajustaba el intérprete.
  Bloque C, ruido real: una frase por intención, grabada otra vez en un lugar ruidoso de verdad.
  Bloque D, prueba en vivo con micrófono en el simulador: latencia de fin de habla a acción y
           comparación de la sincronía labial (se registra sola en logs/voz/).

El orden de lectura se baraja por hablante (semilla fija) para que el cansancio no caiga siempre en las
mismas frases; el nombre del archivo sigue siendo el índice de la frase, que es lo que espera voice_eval.

Uso: python3 tools/voz/generar_guiones.py   (escribe docs/guiones/*.md y docs/GUIONES_VOZ.md)
"""
import json
import os
import random
import re

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
TEAM = [("joserh", "Joserh Kent"), ("jean", "Jean Pierre"), ("joaquin", "Joaquin Charcape"),
        ("alex", "Alex Velasquez"), ("arnold", "Arnold Vasquez")]

# Bloque C: una frase por intención más un rechazo (índices del corpus)
# Bloque A (versión reducida, unos 15 min por persona): 2 formulaciones por intención, 5 rechazos y las 5 órdenes
# compuestas de la sección 9.4. Los números de archivo son los índices del corpus completo, que se conserva
# entero para las pruebas de texto.
BLOQUE_A = [0, 2,            # moverse
            6, 8,            # detenerse
            10, 11,          # seguir
            14, 15,          # inspeccionar
            18, 19,          # localizar
            22, 24,          # evacuar
            26, 27,          # bloquear_ruta
            31, 32,          # activar_luces
            35, 36,          # consultar_estado
            39, 41,          # comparar_rutas
            30, 43, 44, 45, 47,          # rechazos y aclaración
            49, 50, 51, 52, 53]          # órdenes de la sección 9.4

# Bloque B: una consigna libre por grupo de intenciones y un rechazo (índices de voice_libres.json)
BLOQUE_B = [0, 3, 5, 7, 9, 11]

# Bloque C: frases del bloque A grabadas otra vez con ruido real
BLOQUE_C = [0, 22, 31, 35, 45]

# Bloque D: órdenes de la sección 9.4 dichas por micrófono en el simulador (índices del corpus)
BLOQUE_D = [49, 50, 51, 52, 53]

# Por qué existe cada frase "rara" (para que nadie piense que es un error)
NOTES = {
    5: "«Kent» es el apellido de Joserh: prueba que el sistema reconoce a un integrante por su apellido.",
    13: "Debe RECHAZARSE: un avatar no puede seguirse a sí mismo.",
    25: "Debe RECHAZARSE: el puente del piso 2 no llega al suelo.",
    28: "Se acepta aunque la escalera no esté bloqueada (no cambia nada).",
    29: "Debe RECHAZARSE: bloquear las dos escaleras dejaría los pisos 2 y 3 sin salida.",
    30: "Debe RECHAZARSE: hay personas dentro del laboratorio C.",
    43: "Debe RECHAZARSE: no se envía a nadie hacia el fuego.",
    44: "Debe PEDIR ACLARACIÓN: hay aula de física en el piso 1 y en el 2.",
    45: "Debe RECHAZARSE: «Pedro» no es integrante del equipo (prueba de nombre desconocido).",
    46: "Debe RECHAZARSE: el pabellón no tiene cuarto piso.",
    47: "Debe RECHAZARSE: no es una orden del simulador.",
    48: "Debe RECHAZARSE: la evaluación la prueba con la alarma activada (no se apagan luces de emergencia en una evacuación).",
}

# El corpus va sin tildes (el intérprete las normaliza); para leer en voz alta hay que ponerlas
TILDES = {}
for par in ("dirigete:dirígete direccion:dirección electronica:electrónica muevete:muévete ahi:ahí "
            "acompana:acompaña detras:detrás siguete:síguete muestrame:muéstrame esta:está academico:académico "
            "evacuen:evacúen evacuacion:evacuación evacua:evacúa iluminacion:iluminación cual:cuál cuantas:cuántas "
            "cuantos:cuántos situacion:situación mas:más fisica:física sandwich:sándwich que:qué como:cómo donde:dónde "
            "posicion:posición explicame:explícame decision:decisión").split():
    a, b = par.split(":")
    TILDES[a] = b


def hablado(t):
    """Frase con la ortografía que se lee en voz alta (mismo contenido que el corpus)."""
    def rep(m):
        w = m.group(0)
        b = TILDES.get(w.lower(), w)
        return b[0].upper() + b[1:] if w[0].isupper() else b
    t = re.sub(r"[A-Za-z]+", rep, t)
    if t.split()[0].lower() in ("dónde", "cuál", "cuántas", "qué", "cómo"):
        t = "¿" + t + "?"
    return t[0].upper() + t[1:] if t[0] != "¿" else "¿" + t[1].upper() + t[2:]


# --- Variantes por hablante ---------------------------------------------------------------------------
# Nadie se da órdenes a sí mismo: si una frase nombra a quien la graba, ese nombre (o su apellido) se cambia por
# el de otro integrante que no aparezca en la frase, y la etiqueta (destino) se cambia igual. Las variantes se
# guardan en tests/data/voz_hablantes/<hablante>.json y <hablante>_libres.json; voice_eval y test_voice_commands
# las usan, así que la etiqueta siempre corresponde a lo que se dijo.
NOMBRE = {"joserh": "Joserh", "jean": "Jean", "joaquin": "Joaquin", "alex": "Alex", "arnold": "Arnold"}
APELLIDO = {"joserh": "Kent", "jean": None, "joaquin": "Charcape", "alex": "Velasquez", "arnold": "Vasquez"}
ORDEN = [k for k, _ in TEAM]


def _menciona(texto, key):
    pats = [NOMBRE[key]] + ([APELLIDO[key]] if APELLIDO[key] else [])
    return any(re.search(r"\b" + p + r"\b", texto, re.I) for p in pats)


def variante(item, speaker, campo="texto"):
    """Copia de 'item' sin auto-referencias para 'speaker' (clave del integrante). Devuelve (item, compañero o None)."""
    texto = item.get(campo, "")
    if speaker not in NOMBRE or not _menciona(texto, speaker):
        return dict(item), None
    usa_apellido = bool(APELLIDO[speaker]) and re.search(r"\b" + APELLIDO[speaker] + r"\b", texto, re.I)
    i0 = ORDEN.index(speaker)
    for d in range(1, len(ORDEN)):
        cand = ORDEN[(i0 + d) % len(ORDEN)]
        if _menciona(texto, cand) or (usa_apellido and not APELLIDO[cand]):
            continue
        break
    nuevo = dict(item)
    t = re.sub(r"\b" + NOMBRE[speaker] + r"\b", NOMBRE[cand], texto, flags=re.I)
    if APELLIDO[speaker]:
        t = re.sub(r"\b" + APELLIDO[speaker] + r"\b", APELLIDO[cand] or NOMBRE[cand], t, flags=re.I)
    nuevo[campo] = t
    if nuevo.get("destino") == speaker:
        nuevo["destino"] = cand
    return nuevo, cand


def corpus_para(speaker, corpus, libres):
    """Corpus del bloque A y consignas del bloque B tal como las dice 'speaker'."""
    a = [variante(c, speaker, "texto")[0] for c in corpus]
    b = [variante(c, speaker, "consigna")[0] for c in libres]
    return a, b


def escribir_variantes(corpus, libres):
    out = os.path.join(ROOT, "tests/data/voz_hablantes")
    os.makedirs(out, exist_ok=True)
    for key, _ in TEAM:
        a, b = corpus_para(key, corpus, libres)
        desc = f"Generado por tools/voz/generar_guiones.py: frases tal como las graba {key} (sin auto-referencias)."
        json.dump({"descripcion": desc, "frases": a}, open(os.path.join(out, f"{key}.json"), "w", encoding="utf-8"),
                  ensure_ascii=False, indent=1)
        json.dump({"descripcion": desc, "frases": b}, open(os.path.join(out, f"{key}_libres.json"), "w", encoding="utf-8"),
                  ensure_ascii=False, indent=1)


def nota(i, item):
    if i == 5:
        for k, ap in APELLIDO.items():
            if ap and re.search(r"\b" + ap + r"\b", item.get("texto", ""), re.I):
                return f"«{ap}» es el apellido de {NOMBRE[k]}: prueba que el sistema reconoce a un integrante por su apellido."
    if i in NOTES:
        return NOTES[i]
    return "Orden compuesta del enunciado (9.4 / prueba final)." if item.get("compuesta") else ""


FICHA = [
    "Crea un archivo `info.txt` en la misma carpeta que tus audios, con estas líneas (se copia al informe):",
    "",
    "```",
    "hablante: <nombre>",
    "consentimiento firmado: si",
    "microfono: <celular modelo X / audífonos / micrófono de la laptop>",
    "lugar bloque A y B: <cuarto silencioso, dirección aproximada no hace falta>",
    "lugar bloque C: <cafetería / pasillo con gente / calle / ventilador>",
    "fecha: <dd/mm/2026>",
    "```",
]


def guion(key, name, corpus, libres):
    corpus, libres = corpus_para(key, corpus, libres)
    rng = random.Random("grafik-" + key)
    orden_a = list(BLOQUE_A)
    rng.shuffle(orden_a)
    orden_b = list(BLOQUE_B)
    rng.shuffle(orden_b)

    L = [f"# Guion de grabación — {name}", "",
         "Tiempo total: unos 15 minutos. Antes de empezar, firma el consentimiento (ver `docs/GUIONES_VOZ.md`).", "",
         "> **Todo ocurre en el simulador.** Las frases son órdenes para el gemelo digital (el modelo 3D del pabellón), "
         "no instrucciones para hacer algo en la facultad: «Bloquea la escalera posterior» la bloquea en el modelo 3D y los "
         "avatares buscan otra ruta. No hay que ir a la facultad: puedes grabar en tu casa.", "",
         "Hablas como **operador del simulador**: le das órdenes a los avatares de tus compañeros. Tu guion nunca te "
         "nombra a ti: donde la frase original decía tu nombre, ya va el de otro integrante.", "",
         "Reglas para todos los bloques:", "",
         "- Un archivo por frase, con medio segundo de silencio antes y después.",
         "- Si te equivocas, vuelve a grabar **esa** frase con el mismo nombre (se sobrescribe).",
         "- Voz normal, a 30–50 cm del micrófono. No leas como robot: di la frase como se la dirías a alguien.",
         "- El orden está barajado a propósito: sigue la tabla de arriba abajo, pero el **nombre del archivo** es el de la columna «Archivo».",
         "",
         f"## Bloque A — Guion fijo ({len(BLOQUE_A)} frases, lugar silencioso)", "",
         f"Carpeta: `data/voz/{key}/`. Archivos `N.wav`.", "",
         "| Archivo | Lee exactamente esto | Nota |", "|---|---|---|"]
    for i in orden_a:
        L.append(f"| `{i}.wav` | {hablado(corpus[i]['texto'])} | {nota(i, corpus[i])} |")

    L += ["", f"## Bloque B — Con tus propias palabras ({len(BLOQUE_B)} consignas, lugar silencioso)", "",
          f"Misma carpeta: `data/voz/{key}/`. Archivos `L0.wav`, `L1.wav`, ... (con la letra L).", "",
          "**No leas la consigna.** Léela en silencio, piensa cómo lo pedirías tú y dilo de una vez. "
          "No copies las frases del bloque A ni te pongas de acuerdo con los demás: lo que se mide es si el "
          "sistema entiende frases que nadie le enseñó.", "",
          "| Archivo | Consigna (no leer en voz alta) |", "|---|---|"]
    for i in orden_b:
        L.append(f"| `L{i}.wav` | {libres[i]['consigna']} |")

    L += ["", f"## Bloque C — Ruido real ({len(BLOQUE_C)} frases, lugar ruidoso)", "",
          f"Carpeta **distinta**: `data/voz/{key}_ruido/`. Mismos números que en el bloque A.", "",
          "Ve a un lugar con ruido de verdad (cafetería, pasillo con gente, calle, ventilador o música de fondo) "
          "y graba otra vez estas frases. Anota el lugar en el `info.txt` de esa carpeta.", "",
          "| Archivo | Lee exactamente esto |", "|---|---|"]
    for i in BLOQUE_C:
        L.append(f"| `{i}.wav` | {hablado(corpus[i]['texto'])} |")

    L += ["", "## Bloque D — Prueba en vivo en el simulador (5 órdenes, sin archivos)", "",
          "Abre el simulador (`./run.sh`), pulsa **F3** (consola de voz), elige tu avatar en el selector y, en la "
          "pestaña **Privacidad**, marca «Autorizo usar el microfono». Mantén pulsada **Z** mientras dices cada orden y "
          "suéltala al terminar. La consola registra sola la "
          "transcripción, la intención, el resultado y la **latencia de fin de habla a acción** en "
          "`logs/voz/interacciones_<fecha>.csv`.", ""]
    for n, i in enumerate(BLOQUE_D, 1):
        L.append(f"{n}. {hablado(corpus[i]['texto'])}")
    L += ["", "### Instalaciones actuales", "",
          "Prueba también estas órdenes en vivo. Conserva la numeración de las grabaciones anteriores.", "",
          "| N.º | Orden |", "|---|---|"]
    for i, f in enumerate(corpus[55:], 55):
        L.append(f"| {i} | {hablado(f['texto'])} |")
    L += ["",
          "Después, para comparar la sincronía labial (9.3): en la pestaña **Labios** elige cada modo, "
          "**Sin sincronia**, **Basica** y **Visemas del sintetizador**, y en cada uno pulsa «Repetir respuesta (R)». Anota en `info.txt` cuál se ve mejor y si notas la boca adelantada o atrasada "
          "respecto al audio.", "",
          "## Ficha del hablante", ""] + FICHA + ["",
          "Desde el celular: graba en cualquier formato y convierte con "
          f"`tools/voz/convertir.sh <carpeta> {key}` (bloques A y B) y `tools/voz/convertir.sh <carpeta> {key}_ruido` (bloque C)."]
    return L


def main():
    corpus = json.load(open(os.path.join(ROOT, "tests/data/voice_corpus.json"), encoding="utf-8"))["frases"]
    libres = json.load(open(os.path.join(ROOT, "tests/data/voice_libres.json"), encoding="utf-8"))["frases"]

    out_dir = os.path.join(ROOT, "docs/guiones")
    os.makedirs(out_dir, exist_ok=True)
    for key, name in TEAM:
        open(os.path.join(out_dir, f"{key}.md"), "w", encoding="utf-8").write("\n".join(guion(key, name, corpus, libres)) + "\n")
    escribir_variantes(corpus, libres)

    I = ["# Guiones de voz", "",
         "Archivo generado por `tools/voz/generar_guiones.py` a partir de `tests/data/voice_corpus.json` y "
         "`tests/data/voice_libres.json`. No lo edites a mano: cambia el corpus y vuelve a generarlo.", "",
         "**Versión para imprimir o enviar:** `docs/guiones/Guiones_de_voz.pdf`, un solo PDF con una sección por persona, "
         "generado con `tools/voz/guiones_pdf.py` (requiere `reportlab`).", "",
         "**Nadie se nombra a sí mismo.** Si una frase menciona a quien la graba, su guion la trae con el nombre de otro "
         "integrante (y la etiqueta esperada cambia igual, en `tests/data/voz_hablantes/`). Por eso las tablas de abajo son "
         "las frases base y cada guion personal puede variar en el nombre.", "",
         "## Qué pide el enunciado y cómo se cubre", "",
         "| Requisito (9.2 / 9.3) | Cómo se cubre |", "|---|---|",
         "| Al menos tres hablantes voluntarios | Graban los 5 integrantes (con 3 completos ya se cumple). |",
         "| Diez intenciones con formulaciones alternativas | Bloque A: de 4 a 6 formulaciones por intención. Bloque B: formulaciones de cada hablante, que el sistema nunca vio. |",
         "| Condiciones de ruido diferenciadas | Bloque A con ruido sintético controlado (limpio, blanco 20 dB, murmullo 10 y 5 dB) y bloque C con ruido real. |",
         "| Matriz de confusión / tabla de errores | `results/voice_eval_confusion.txt`, una para el guion fijo y otra para la formulación libre. |",
         "| Tasa de éxito, rechazo correcto | `results/voice_eval_audio.json`, por hablante y condición. |",
         "| Latencia de fin de habla a acción | Bloque D, registrada en `logs/voz/interacciones_<fecha>.csv`. |",
         "| Comparar con y sin sincronía labial | Bloque D, los tres modos de la consola. |", "",
         "## Diseño", "",
         f"- **Bloque A, guion fijo ({len(BLOQUE_A)} frases):** todos graban todas (cambiando el nombre propio por el de un compañero). Al ser un diseño cruzado (cada hablante "
         "dice las mismas frases), la diferencia entre hablantes no se confunde con la dificultad de las frases.",
         f"- **Bloque B, con sus propias palabras ({len(BLOQUE_B)} consignas):** mide la generalización. El bloque A se "
         "escribió mientras se ajustaba el intérprete local, así que su 100 % en texto está sobreajustado. "
         "**No se debe ajustar el intérprete mirando estas grabaciones.**",
         f"- **Bloque C, ruido real ({len(BLOQUE_C)} frases):** una por intención y un rechazo, en un lugar ruidoso.",
         "- **Bloque D, en vivo (5 órdenes de la sección 9.4):** con el micrófono en el simulador.",
         "- El orden de lectura está barajado por hablante para que el cansancio no caiga siempre en las mismas frases.",
         "", "## Guiones", ""]
    for key, name in TEAM:
        I.append(f"- [{name}](guiones/{key}.md) → `data/voz/{key}/` y `data/voz/{key}_ruido/`")
    I += ["", "## Consentimiento (9.5)", "",
          "Antes de grabar, cada hablante firma una línea como esta (papel o mensaje escrito, que guarda el líder):", "",
          "> Autorizo que mi voz se grabe para evaluar el reconocimiento de voz del proyecto de Computación Gráfica 2026. "
          "Las grabaciones se guardan solo en la computadora del equipo, no se suben al repositorio (`data/voz/` y "
          "`*.wav` están en `.gitignore`) y se borran al terminar el curso o cuando lo pida.", "",
          "Para borrar las grabaciones de alguien: `rm -r data/voz/<hablante> data/voz/<hablante>_ruido`. Los registros de "
          "la consola se borran con «Borrar todo» en la pestaña de privacidad.", "",
          "## Formato de los archivos", "",
          "- **WAV PCM, 16 000 Hz, mono, 16 bits.** `tools/voz/convertir.sh` convierte cualquier formato del celular "
          "(necesita `ffmpeg` o GStreamer: `sudo apt install ffmpeg`).",
          "- **Nombres:** `N.wav` para los bloques A y C, `LN.wav` para el bloque B; sin ceros a la izquierda.",
          "- **Carpetas:** en minúsculas y sin tildes: `data/voz/jean/`, `data/voz/jean_ruido/`.",
          "", "## Evaluar", "",
          "```bash",
          "./build/voice_eval          # results/voice_eval_audio.json y results/voice_eval_confusion.txt",
          "GRAFIK_EVAL_FALLOS=1 ./build/voice_eval   # además lista cada fallo con lo que oyó Whisper",
          "```", "",
          "`voice_eval` detecta las carpetas solo: las normales se evalúan en las 4 condiciones de ruido sintético, las "
          "`_ruido` tal como se grabaron, y los archivos `L*.wav` aparte, como «libres». Si falta una frase, se omite.", "",
          "## Frases del bloque A", "",
          "| N.º | Frase | Intención esperada | ¿Se ejecuta? |", "|---|---|---|---|"]
    for i in BLOQUE_A:
        f = corpus[i]
        I.append(f"| {i} | {hablado(f['texto'])} | {f['intencion']} | {'sí' if f.get('aceptar', True) else 'no (rechazo correcto)'} |")
    I += ["", "## Órdenes adicionales para las instalaciones actuales", "",
          "| N.º | Frase | Destino esperado |", "|---|---|---|"]
    for i, f in enumerate(corpus[55:], 55):
        I.append(f"| {i} | {hablado(f['texto'])} | {f['destino']} |")
    I += ["", "## Consignas del bloque B", "", "| Archivo | Consigna | Intención esperada | ¿Se ejecuta? |", "|---|---|---|---|"]
    for i in BLOQUE_B:
        f = libres[i]
        I.append(f"| L{i} | {f['consigna']} | {f['intencion']} | {'sí' if f.get('aceptar', True) else 'no'} |")
    open(os.path.join(ROOT, "docs/GUIONES_VOZ.md"), "w", encoding="utf-8").write("\n".join(I) + "\n")
    print(f"{len(TEAM)} guiones: {len(BLOQUE_A)} frases A, {len(BLOQUE_B)} consignas B, {len(BLOQUE_C)} frases C, {len(BLOQUE_D)} órdenes D")


if __name__ == "__main__":
    main()
