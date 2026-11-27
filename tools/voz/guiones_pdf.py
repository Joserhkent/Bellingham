#!/usr/bin/env python3
"""PDF imprimible con los guiones de grabación (mismo contenido y orden que docs/guiones/*.md).

Escribe un solo PDF, docs/guiones/Guiones_de_voz.pdf: instrucciones generales y una sección por persona,
con índice y marcadores para saltar a cada sección.
Requiere reportlab:  pip install reportlab   (o en un entorno virtual)
Uso: python3 tools/voz/guiones_pdf.py
"""
import json
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import generar_guiones as G  # noqa: E402

from reportlab.lib import colors
from reportlab.lib.enums import TA_CENTER
from reportlab.lib.pagesizes import A4
from reportlab.lib.styles import ParagraphStyle, getSampleStyleSheet
from reportlab.lib.units import cm
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.platypus import (KeepTogether, PageBreak, Paragraph, SimpleDocTemplate, Spacer, Table,
                                TableStyle)

FONT_DIR = "/usr/share/fonts/truetype/dejavu"
pdfmetrics.registerFont(TTFont("DV", os.path.join(FONT_DIR, "DejaVuSans.ttf")))
pdfmetrics.registerFont(TTFont("DV-B", os.path.join(FONT_DIR, "DejaVuSans-Bold.ttf")))
pdfmetrics.registerFont(TTFont("DV-I", os.path.join(FONT_DIR, "DejaVuSans-Oblique.ttf")))
pdfmetrics.registerFontFamily("DV", normal="DV", bold="DV-B", italic="DV-I", boldItalic="DV-B")

AZUL = colors.HexColor("#1F3A5F")
GRIS = colors.HexColor("#F1F3F6")
LINEA = colors.HexColor("#B8C0CC")
ROJO = colors.HexColor("#9B1C1C")

ss = getSampleStyleSheet()
T = ParagraphStyle("t", parent=ss["Title"], fontName="DV-B", fontSize=20, textColor=AZUL, spaceAfter=6)
SUB = ParagraphStyle("sub", parent=ss["Normal"], fontName="DV", fontSize=11, alignment=TA_CENTER, textColor=colors.grey)
H1 = ParagraphStyle("h1", parent=ss["Heading1"], fontName="DV-B", fontSize=16, textColor=AZUL, spaceBefore=4, spaceAfter=6)
H2 = ParagraphStyle("h2", parent=ss["Heading2"], fontName="DV-B", fontSize=12.5, textColor=AZUL, spaceBefore=10, spaceAfter=4)
P = ParagraphStyle("p", parent=ss["Normal"], fontName="DV", fontSize=9.5, leading=13, spaceAfter=4)
LI = ParagraphStyle("li", parent=P, leftIndent=12, bulletIndent=2, spaceAfter=2)
CELL = ParagraphStyle("c", parent=P, fontSize=9, leading=11.5, spaceAfter=0)
CELLB = ParagraphStyle("cb", parent=CELL, fontName="DV-B")
NOTE = ParagraphStyle("n", parent=CELL, fontSize=7.8, leading=10, textColor=ROJO)
HW = ParagraphStyle("hw", parent=CELLB, textColor=colors.white)
MONO = ParagraphStyle("m", parent=CELL, fontName="DV-B", fontSize=8.5)

W = A4[0] - 3.2 * cm   # ancho útil


def esc(t):
    return t.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")


def md(t):
    """**negrita** y `código` mínimos del markdown de los guiones."""
    import re
    t = esc(t)
    t = re.sub(r"\*\*(.+?)\*\*", r"<b>\1</b>", t)
    t = re.sub(r"`(.+?)`", r"<font name='DV-B' color='#1F3A5F'>\1</font>", t)
    return t


def tabla(header, rows, widths, repeat=1):
    data = [[Paragraph(h, HW) for h in header]] + rows
    t = Table(data, colWidths=widths, repeatRows=repeat)
    t.setStyle(TableStyle([
        ("BACKGROUND", (0, 0), (-1, 0), AZUL), ("TEXTCOLOR", (0, 0), (-1, 0), colors.white),
        ("GRID", (0, 0), (-1, -1), 0.4, LINEA), ("VALIGN", (0, 0), (-1, -1), "MIDDLE"),
        ("ROWBACKGROUNDS", (0, 1), (-1, -1), [colors.white, GRIS]),
        ("TOPPADDING", (0, 0), (-1, -1), 3), ("BOTTOMPADDING", (0, 0), (-1, -1), 3),
    ]))
    return t


def caja(paras):
    t = Table([[paras]], colWidths=[W])
    t.setStyle(TableStyle([("BOX", (0, 0), (-1, -1), 0.8, AZUL), ("BACKGROUND", (0, 0), (-1, -1), GRIS),
                           ("LEFTPADDING", (0, 0), (-1, -1), 8), ("RIGHTPADDING", (0, 0), (-1, -1), 8),
                           ("TOPPADDING", (0, 0), (-1, -1), 6), ("BOTTOMPADDING", (0, 0), (-1, -1), 6)]))
    return t


CHK = "☐"   # casilla vacía para marcar a mano


def instrucciones_generales():
    s = [Paragraph("Guiones de grabación de voz", T),
         Paragraph("Gemelo digital del Pabellón de Informática · Computación Gráfica 2026 · UNT", SUB),
         Spacer(1, 10),
         caja([Paragraph("<b>Importante: todo ocurre en el simulador.</b> Las frases son órdenes de voz para el gemelo "
                         "digital (el modelo 3D del pabellón), no instrucciones para hacer algo en la facultad. «Bloquea la "
                         "escalera posterior» marca esa escalera como bloqueada <b>en el modelo 3D</b> (por ejemplo por "
                         "escombros) y los avatares buscan otra ruta; «Simula un incendio» crea un fuego virtual. "
                         "<b>No hay que ir a la facultad ni hacer nada físico</b>: puedes grabar en tu casa.", P)]),
         Spacer(1, 4),
         Paragraph("Para qué sirve", H2),
         Paragraph("El enunciado (sección 9.2) exige probar el reconocimiento de voz con <b>al menos tres hablantes</b>, en "
                   "<b>condiciones de ruido diferenciadas</b>, y reportar una <b>matriz de confusión</b>, la tasa de éxito, "
                   "la tasa de rechazo correcto y la latencia. Con estas grabaciones el programa <font name='DV-B'>voice_eval</font> "
                   "calcula todo eso solo.", P),
         Paragraph("Qué graba cada persona (unos 15 minutos)", H2),
         tabla(["Bloque", "Qué haces", "Dónde", "Carpeta y nombre"], [
             [Paragraph("<b>A</b>", CELL), Paragraph(f"Lees {len(G.BLOQUE_A)} frases tal cual están escritas", CELL),
              Paragraph("Lugar silencioso", CELL), Paragraph("<b>&lt;nombre&gt;/</b>  N.wav (número de tu tabla)", CELL)],
             [Paragraph("<b>B</b>", CELL), Paragraph(f"Dices {len(G.BLOQUE_B)} consignas <b>con tus propias palabras</b> (no se leen)", CELL),
              Paragraph("Lugar silencioso", CELL), Paragraph("<b>&lt;nombre&gt;/</b>  LN.wav (con la letra L)", CELL)],
             [Paragraph("<b>C</b>", CELL), Paragraph(f"Repites {len(G.BLOQUE_C)} frases del bloque A", CELL),
              Paragraph("Lugar <b>ruidoso</b> real", CELL), Paragraph("<b>&lt;nombre&gt;_ruido/</b>  N.wav", CELL)],
             [Paragraph("<b>D</b>", CELL), Paragraph("Das 5 órdenes por micrófono en el simulador", CELL),
              Paragraph("Frente a la laptop", CELL), Paragraph("No se graban archivos: lo registra el programa", CELL)],
         ], [1.8 * cm, 6.4 * cm, 3.3 * cm, W - 11.5 * cm]),
         Paragraph("Formato de los archivos", H2)]
    for t in ["<b>Un archivo por frase.</b> Medio segundo de silencio antes y después de hablar.",
              "<b>Nombre = número de la frase</b>, sin ceros a la izquierda: <font name='DV-B'>5.wav</font>, no "
              "<font name='DV-B'>05.wav</font>. Las del bloque B llevan una L delante: <font name='DV-B'>L3.wav</font>.",
              "<b>Cualquier formato sirve</b>: .m4a, .mp3, .ogg, .opus o .wav. El equipo los convierte después a WAV de "
              "16 000 Hz, mono y 16 bits. <b>Lo único que importa es que el nombre sea el número correcto.</b>",
              "<b>Carpetas</b> en minúsculas y sin tildes: <font name='DV-B'>jean</font>, <font name='DV-B'>jean_ruido</font>, "
              "<font name='DV-B'>joaquin</font>, <font name='DV-B'>alex</font>, <font name='DV-B'>arnold</font>, "
              "<font name='DV-B'>joserh</font>.",
              "Si te equivocas, <b>vuelve a grabar esa frase con el mismo nombre</b> (reemplaza a la anterior)."]:
        s.append(Paragraph(t, LI, bulletText="•"))
    s += [Paragraph("Cómo grabar con el celular", H2)]
    for i, t in enumerate([
            "Usa la <b>grabadora del celular</b> (Grabadora de voz, Recorder o similar), <b>no</b> las notas de voz de "
            "WhatsApp: las notas de voz se guardan con nombres como «PTT-20261127-WA0003.opus» y no se sabe qué frase es cada una.",
            "Ponlo a 30–50 cm de la boca, sin taparlo. Graba la frase, detén y <b>renombra el archivo con su número</b> en ese "
            "momento: <font name='DV-B'>22</font>, <font name='DV-B'>L3</font>… (la extensión la pone el celular, no la cambies).",
            "Habla con voz normal, como si le dieras la orden a una persona. No leas como robot ni grites.",
            "Marca la casilla ☐ de la frase cuando la tengas lista.",
            "Al terminar, envía los archivos a Joserh por WhatsApp <b>como documento</b> (clip → Documento) o por Drive. "
            "Así llegan con su nombre. Manda aparte los del bloque C y avisa que son los «con ruido».",
            "Joserh convierte con <font name='DV-B'>tools/voz/convertir.sh &lt;carpeta&gt; &lt;nombre&gt;</font> y "
            "<font name='DV-B'>tools/voz/convertir.sh &lt;carpeta&gt; &lt;nombre&gt;_ruido</font>; luego ejecuta "
            "<font name='DV-B'>./build/voice_eval</font>."], 1):
        s.append(Paragraph(t, LI, bulletText=f"{i}."))
    s += [Paragraph("Reglas importantes", H2)]
    for t in ["Hablas como <b>operador del simulador</b>: le das órdenes a los avatares de tus compañeros. Tu sección "
              "<b>nunca te nombra a ti</b>: por eso las frases cambian un poco de una persona a otra.",
              "Algunas frases <b>deben ser rechazadas</b> por el sistema (por ejemplo «Pedro ve al laboratorio C»). Están a "
              "propósito: léelas igual que las demás.",
              "En el bloque B <b>no copies</b> frases del bloque A ni te pongas de acuerdo con los demás: se mide si el "
              "sistema entiende frases que nadie le enseñó.",
              "El orden de las frases está <b>barajado a propósito</b> y es distinto para cada uno. Sigue tu tabla de arriba "
              "abajo y usa el número de la columna «Archivo»."]:
        s.append(Paragraph(t, LI, bulletText="•"))
    s += [Spacer(1, 8), caja([
        Paragraph("<b>Privacidad.</b> Las grabaciones se guardan solo en la computadora del equipo, no se suben al "
                  "repositorio y se borran al terminar el curso o cuando lo pidas. El audio nunca se envía a internet: "
                  "el reconocimiento de voz (Whisper) funciona en la laptop.", P)])]
    return s


def guion_persona(key, name, corpus, libres):
    corpus, libres = G.corpus_para(key, corpus, libres)   # sin auto-referencias, igual que docs/guiones/<key>.md
    # Mismo orden barajado que generar_guiones.guion()
    rng = random.Random("grafik-" + key)
    orden_a = list(G.BLOQUE_A)
    rng.shuffle(orden_a)
    orden_b = list(G.BLOQUE_B)
    rng.shuffle(orden_b)
    carpeta = key

    titulo = Paragraph(f"Guion de grabación — {esc(name)}", H1)
    titulo._bookmark = (key, name)
    s = [titulo,
         Paragraph(f"Carpetas: <b>{esc(carpeta)}/</b> (bloques A y B) y <b>{esc(carpeta)}_ruido/</b> (bloque C).", P)]

    # Consentimiento y ficha
    s += [caja([
        Paragraph("<b>Consentimiento</b> (firmar antes de grabar)", P),
        Paragraph("Autorizo que mi voz se grabe para evaluar el reconocimiento de voz del proyecto de Computación Gráfica "
                  "2026. Las grabaciones se guardan solo en la computadora del equipo, no se suben al repositorio y se "
                  "borran al terminar el curso o cuando lo pida.", P),
        Spacer(1, 6),
        Paragraph("Nombre: ______________________________   Firma: ____________________   Fecha: ___/___/2026", P),
    ]), Spacer(1, 6),
        Paragraph("Ficha del hablante (se copia en <font name='DV-B'>info.txt</font>)", H2),
        tabla(["Dato", "Respuesta"], [
            [Paragraph("Micrófono o celular (modelo)", CELL), ""],
            [Paragraph("Lugar de los bloques A y B", CELL), ""],
            [Paragraph("Lugar y tipo de ruido del bloque C (cafetería, pasillo, calle, ventilador, música…)", CELL), ""],
            [Paragraph("Fecha de grabación", CELL), ""],
            [Paragraph("Sincronía labial que se ve mejor (bloque D): sin sincronía / básica / fonemas", CELL), ""],
            [Paragraph("¿La boca va adelantada, atrasada o a tiempo respecto al audio?", CELL), ""],
        ], [8.5 * cm, W - 8.5 * cm])]

    # Bloque A
    s += [Spacer(1, 10), Paragraph(f"Bloque A — Lee exactamente esto ({len(G.BLOQUE_A)} frases, lugar silencioso)", H2),
          Paragraph(f"Carpeta <b>{esc(carpeta)}/</b>. Nombre del archivo = número de la columna «Archivo».", P)]
    rows = []
    for i in orden_a:
        n = G.nota(i, corpus[i])
        frase = [Paragraph(esc(G.hablado(corpus[i]["texto"])), CELL)]
        if n:
            frase.append(Paragraph(esc(n), NOTE))
        rows.append([Paragraph(CHK, CELL), Paragraph(f"{i}.wav", MONO), frase])
    s.append(tabla(["✓", "Archivo", "Frase"], rows, [0.8 * cm, 1.9 * cm, W - 2.7 * cm]))

    # Bloque B
    s += [PageBreak(), Paragraph(f"Bloque B — Dilo con tus propias palabras ({len(G.BLOQUE_B)} consignas, lugar silencioso)", H2),
          caja([Paragraph("<b>No leas la consigna en voz alta.</b> Léela en silencio, piensa cómo lo pedirías tú y dilo de "
                          "una vez. Ejemplo (no está en tu lista): la consigna «Pide que todos vayan al "
                          "aula de cómputo 4» se puede decir «Todos al aula 4» o «Necesito que vayan todos a la "
                          "sala de cómputo cuatro».", P)]),
          Spacer(1, 6)]
    rows = [[Paragraph(CHK, CELL), Paragraph(f"L{i}.wav", MONO), Paragraph(esc(libres[i]["consigna"]), CELL)] for i in orden_b]
    s.append(tabla(["✓", "Archivo", "Consigna (no leer en voz alta)"], rows, [0.8 * cm, 1.9 * cm, W - 2.7 * cm]))

    # Bloque C
    s += [Spacer(1, 10), KeepTogether([
        Paragraph(f"Bloque C — Ruido real ({len(G.BLOQUE_C)} frases, lugar ruidoso)", H2),
        Paragraph(f"Carpeta <b>distinta</b>: <b>{esc(carpeta)}_ruido/</b>. Ve a un lugar con ruido de verdad y graba otra vez "
                  "estas frases. Mismos números que en el bloque A.", P),
        tabla(["✓", "Archivo", "Frase"],
              [[Paragraph(CHK, CELL), Paragraph(f"{i}.wav", MONO), Paragraph(esc(G.hablado(corpus[i]["texto"])), CELL)]
               for i in G.BLOQUE_C], [0.8 * cm, 1.9 * cm, W - 2.7 * cm])])]

    # Bloque D
    pasos = [
        "Abre el simulador (<font name='DV-B'>./run.sh</font>) y pulsa <b>F3</b> (consola de voz).",
        "Elige tu avatar en el selector. En la pestaña <b>Privacidad</b> marca «Autorizo usar el microfono».",
        "<b>Mantén pulsada Z</b> mientras dices cada orden y suéltala al terminar. Espera la respuesta antes de la siguiente.",
    ]
    d = [Paragraph("Bloque D — Prueba en vivo en el simulador (sin archivos)", H2),
         Paragraph("El programa guarda solo la transcripción, la intención, el resultado y la latencia de fin de habla a "
                   "acción en <font name='DV-B'>logs/voz/</font>. Si puedes, <b>filma la pantalla con otro celular</b>: sirve "
                   "para el video del proyecto y para medir el desfase de los labios.", P)]
    for k, t in enumerate(pasos, 1):
        d.append(Paragraph(t, LI, bulletText=f"{k}."))
    d.append(Spacer(1, 4))
    d.append(tabla(["✓", "Orden", "Frase"],
                   [[Paragraph(CHK, CELL), Paragraph(str(k), MONO), Paragraph(esc(G.hablado(corpus[i]["texto"])), CELL)]
                    for k, i in enumerate(G.BLOQUE_D, 1)], [0.8 * cm, 1.4 * cm, W - 2.2 * cm]))
    d.append(Spacer(1, 6))
    d.append(Paragraph("<b>Comparar la sincronía labial:</b> en la pestaña <b>Labios</b> elige <b>Sin sincronia</b>, "
                       "luego <b>Basica</b> y luego <b>Fonemas eSpeak</b>; con cada uno pulsa «Repetir respuesta (R)». "
                       "Anota en la ficha cuál se ve mejor.", P))
    s += [Spacer(1, 10), KeepTogether(d)]
    return s


def pie(canvas, doc):
    canvas.saveState()
    canvas.setFont("DV", 7.5)
    canvas.setFillColor(colors.grey)
    canvas.drawString(1.6 * cm, 1.0 * cm, "Guiones de voz · Gemelo digital UNT · Computación Gráfica 2026")
    canvas.drawRightString(A4[0] - 1.6 * cm, 1.0 * cm, f"Página {doc.page}")
    canvas.restoreState()


class Doc(SimpleDocTemplate):
    """Marcadores del PDF y número de página de cada sección para el índice."""
    paginas = {}

    def afterFlowable(self, f):
        bm = getattr(f, "_bookmark", None)
        if bm:
            key, name = bm
            self.canv.bookmarkPage(key)
            self.canv.addOutlineEntry(name, key, level=0)
            Doc.paginas[key] = self.page


def indice(personas, paginas):
    rows = [[Paragraph(f"<a href='#{k}' color='#1F3A5F'>{esc(n)}</a>", CELL), Paragraph(str(paginas.get(k, "")), CELL)]
            for k, n in personas]
    return [Paragraph("Secciones", H2),
            Paragraph("Cada persona imprime o abre solo su sección. Haz clic en el nombre para saltar a ella.", P),
            tabla(["Persona", "Página"], rows, [W - 2.5 * cm, 2.5 * cm])]


def main():
    corpus = json.load(open(os.path.join(G.ROOT, "tests/data/voice_corpus.json"), encoding="utf-8"))["frases"]
    libres = json.load(open(os.path.join(G.ROOT, "tests/data/voice_libres.json"), encoding="utf-8"))["frases"]
    path = os.path.join(G.ROOT, "docs/guiones/Guiones_de_voz.pdf")
    personas = G.TEAM

    def historia(paginas):
        h = instrucciones_generales() + indice(personas, paginas)
        for key, name in personas:
            h += [PageBreak()] + guion_persona(key, name, corpus, libres)
        return h

    # Dos pasadas: la primera mide en qué página empieza cada sección, la segunda escribe el índice con esos números
    for _ in range(2):
        paginas = dict(Doc.paginas)
        Doc.paginas = {}
        doc = Doc(path, pagesize=A4, leftMargin=1.6 * cm, rightMargin=1.6 * cm, topMargin=1.5 * cm,
                  bottomMargin=1.6 * cm, title="Guiones de grabación de voz", author="Equipo grafiK")
        doc.build(historia(paginas), onFirstPage=pie, onLaterPages=pie)
    print("PDF:", path, Doc.paginas)


if __name__ == "__main__":
    main()
