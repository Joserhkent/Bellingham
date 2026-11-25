#!/usr/bin/env python3
"""Genera los guiones de grabación por integrante a partir de tests/data/voice_corpus.json.

Cada frase la graban exactamente 3 integrantes (requisito 9.5: al menos tres hablantes), en rotación:
la frase n la graban los integrantes (n, n+1, n+2) mod 5. Así cada uno graba 33 de las 55 frases y cada
frase queda con 3 voces distintas para comparar. El número de archivo es el índice de la frase en el
corpus, que es lo que voice_eval espera: data/voz/<integrante>/<n>.wav

Uso: python3 tools/voz/generar_guiones.py   (escribe docs/guiones/*.md y docs/GUIONES_VOZ.md)
"""
import json
import os

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
TEAM = [("joserh", "Joserh Kent"), ("jean", "Jean Pierre"), ("joaquin", "Joaquin Charcape"),
        ("alex", "Alex Velasquez"), ("arnold", "Arnold Vasquez")]
SPEAKERS_PER_PHRASE = 3

# Por qué existe cada frase "rara" (para que nadie piense que es un error)
NOTES = {
    5: "«Kent» es el apellido de Joserh: prueba que el sistema reconoce a un integrante por su apellido.",
    13: "Debe RECHAZARSE: nadie puede seguirse a sí mismo.",
    25: "Debe RECHAZARSE: el puente del piso 2 no llega al suelo.",
    29: "Debe RECHAZARSE: bloquear las dos escaleras dejaría los pisos 2 y 3 sin salida.",
    30: "Debe RECHAZARSE: hay personas dentro del laboratorio C.",
    43: "Debe RECHAZARSE: no se envía a nadie hacia el fuego.",
    44: "Debe PEDIR ACLARACIÓN: hay aula de física en el piso 1 y en el 2.",
    45: "Debe RECHAZARSE: «Pedro» no es integrante del equipo (prueba de nombre desconocido).",
    46: "Debe RECHAZARSE: el pabellón no tiene cuarto piso.",
    47: "Debe RECHAZARSE: no es una orden del simulador.",
    48: "Debe RECHAZARSE durante una evacuación.",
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
    import re
    def rep(m):
        w = m.group(0)
        b = TILDES.get(w.lower(), w)
        return b[0].upper() + b[1:] if w[0].isupper() else b
    t = re.sub(r"[A-Za-z]+", rep, t)
    if t.split()[0].lower() in ("dónde", "cuál", "cuántas", "qué", "cómo"):
        t = "¿" + t + "?"
    return t[0].upper() + t[1:] if t[0] != "¿" else "¿" + t[1].upper() + t[2:]


def main():
    corpus = json.load(open(os.path.join(ROOT, "tests/data/voice_corpus.json"), encoding="utf-8"))["frases"]
    n = len(corpus)
    assign = {key: [] for key, _ in TEAM}
    for i in range(n):
        for k in range(SPEAKERS_PER_PHRASE):
            assign[TEAM[(i + k) % len(TEAM)][0]].append(i)

    out_dir = os.path.join(ROOT, "docs/guiones")
    os.makedirs(out_dir, exist_ok=True)
    for key, name in TEAM:
        idx = assign[key]
        lines = [f"# Guion de grabación — {name}", "",
                 f"Graba **{len(idx)} frases**. Cada una va en su propio archivo, con el **número exacto** de la "
                 f"columna «Archivo». Guarda todo en la carpeta `data/voz/{key}/`.", "",
                 "Habla como operador del simulador: le das órdenes a los avatares. Si una frase nombra a tu propio "
                 "personaje («Joserh, detente»), es normal: la dice el operador, no el avatar.", "",
                 "| Archivo | Lee exactamente esto | Nota |", "|---|---|---|"]
        for i in idx:
            note = NOTES.get(i, "Orden compuesta del enunciado (9.4 / prueba final)." if corpus[i].get("compuesta") else "")
            lines.append(f"| `{i}.wav` | {hablado(corpus[i]['texto'])} | {note} |")
        lines += ["", "Formato: WAV, 16 000 Hz, mono, 16 bits (ver `docs/GUIONES_VOZ.md`)."]
        open(os.path.join(out_dir, f"{key}.md"), "w", encoding="utf-8").write("\n".join(lines) + "\n")

    who = {i: [name.split()[0] for key, name in TEAM if i in assign[key]] for i in range(n)}
    idx_lines = ["# Guiones de voz por integrante", "",
                 "Archivo generado por `tools/voz/generar_guiones.py` a partir de `tests/data/voice_corpus.json`.", "",
                 "## Quién graba qué", "",
                 f"Cada frase la graban **{SPEAKERS_PER_PHRASE} integrantes distintos** (el enunciado pide al menos tres "
                 f"hablantes). Cada integrante tiene su guion, con solo sus frases:", ""]
    for key, name in TEAM:
        idx_lines.append(f"- [{name}](guiones/{key}.md): {len(assign[key])} frases → carpeta `data/voz/{key}/`")
    idx_lines += ["", "| N.º | Frase | La graban |", "|---|---|---|"]
    for i in range(n):
        idx_lines.append(f"| {i} | {hablado(corpus[i]['texto'])} | {', '.join(who[i])} |")
    idx_lines += ["", "## Formato de los archivos", "",
                  "- **WAV PCM, 16 000 Hz, mono, 16 bits.** Es lo que usa Whisper; otro formato se convierte.",
                  "- **Nombre = número de la frase**, sin ceros a la izquierda: `0.wav`, `5.wav`, `54.wav`.",
                  "- **Ruta:** `data/voz/<integrante>/<n>.wav`, con la carpeta en minúsculas y sin tildes: "
                  "`joserh`, `jean`, `joaquin`, `alex`, `arnold`.",
                  "- **Un archivo por frase**, con medio segundo de silencio antes y después.",
                  "- Graba en un lugar **silencioso**, a 30–50 cm del micrófono y con voz normal. El ruido (blanco a "
                  "20 dB y murmullo a 10 y 5 dB) lo añade `voice_eval`, así que no hay que grabar con ruido.",
                  "- Sirve el celular: graba en cualquier formato, nombra cada archivo con su número y convierte "
                  "toda la carpeta con `tools/voz/convertir.sh <carpeta_origen> <integrante>`, que usa "
                  "`ffmpeg -i N.m4a -ar 16000 -ac 1 -sample_fmt s16 N.wav`.",
                  "- Otra opción: en la consola de voz del simulador, marca «Autorizo usar el micrófono» y «Guardar "
                  "grabaciones», y luego renombra los archivos `turno_k.wav` según la tabla.",
                  "", "Luego ejecuta `./build/voice_eval`. Detecta las carpetas, evalúa a cada hablante en las 4 "
                  "condiciones de ruido y escribe `results/voice_eval_audio.json`."]
    open(os.path.join(ROOT, "docs/GUIONES_VOZ.md"), "w", encoding="utf-8").write("\n".join(idx_lines) + "\n")
    print({k: len(v) for k, v in assign.items()})


if __name__ == "__main__":
    main()
