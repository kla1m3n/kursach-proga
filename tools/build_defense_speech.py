"""Build the rehearsal text from the same content used in slide notes."""
import json
import re
from pathlib import Path
from xml.sax.saxutils import escape

from reportlab.lib import colors
from reportlab.lib.styles import ParagraphStyle
from reportlab.lib.units import mm
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.platypus import SimpleDocTemplate, Paragraph, Spacer, KeepTogether

ROOT = Path(__file__).resolve().parents[1]
data = json.loads((ROOT / "tools/presentation_content.json").read_text(encoding="utf-8"))
slides = data["slides"]
seconds = sum(slide["seconds"] for slide in slides)
words = sum(len(re.findall(r"\S+", slide["notes"])) for slide in slides)
intro = ("ТЕКСТ ВЫСТУПЛЕНИЯ\nКлименко Станислав Сергеевич, 8В51Т\n"
         f"Ориентир: {seconds // 60} мин {seconds % 60:02d} с, {words} слов.\n"
         "Время включает короткие паузы и демонстрацию. Один раз прочитай вслух с таймером.\n"
         "Названия слайдов и время произносить не нужно. Текст также есть в заметках PowerPoint.\n")
parts = [intro]
elapsed = 0
for i, slide in enumerate(slides, 1):
    end = elapsed + slide["seconds"]
    stamp = f"{elapsed // 60}:{elapsed % 60:02d}-{end // 60}:{end % 60:02d}"
    parts.append(f"Слайд {i}. {slide['title']} ({stamp})\n\n{slide['notes']}")
    elapsed = end
parts.append("ПЕРЕД ЗАЩИТОЙ\n"
             "1. Открой презентацию и проверь шрифты на компьютере аудитории.\n"
             "2. Собери Release и проверь команды слайда 9. Команда reset стирает только выбранный прогресс.\n"
             "3. Для репетиции используй demo.json. Не запускай несколько копий с одним файлом.\n"
             "4. Повтори ответы из docs/defense.txt: constexpr, CAS, shared_ptr, PIMPL, JSON, арена и пул.\n"
             "5. Уточни у преподавателя требования Suik.dll и BMP. Не утверждай, что эти части реализованы.\n")
out = ROOT / "output"
(out / "defense_speech.txt").write_text("\n\n".join(parts), encoding="utf-8")
fonts = Path("C:/Windows/Fonts")
pdfmetrics.registerFont(TTFont("Speech", str(fonts / "arial.ttf")))
pdfmetrics.registerFont(TTFont("SpeechBold", str(fonts / "arialbd.ttf")))
body = ParagraphStyle("body", fontName="Speech", fontSize=12, leading=17, spaceAfter=12)
heading = ParagraphStyle("heading", fontName="SpeechBold", fontSize=14, leading=19,
                         spaceBefore=12, spaceAfter=9, keepWithNext=True)
small = ParagraphStyle("small", parent=body, fontSize=10, leading=14, textColor=colors.HexColor("#555555"))
story = [Paragraph("Текст выступления", heading),
         Paragraph(escape(intro.split("\n", 1)[1]).replace("\n", "<br/>"), small), Spacer(1, 5 * mm)]
for part in parts[1:-1]:
    title, text = part.split("\n\n", 1)
    story.append(KeepTogether([Paragraph(escape(title), heading), Paragraph(escape(text), body)]))
story.append(Paragraph("Перед защитой", heading))
for line in parts[-1].splitlines()[1:]:
    story.append(Paragraph(escape(line), small))

def footer(canvas, doc):
    canvas.setFont("Speech", 9)
    canvas.drawRightString(190 * mm, 12 * mm, str(doc.page))

SimpleDocTemplate(str(out / "defense_speech.pdf"), pagesize=(210 * mm, 297 * mm),
                  leftMargin=20 * mm, rightMargin=20 * mm, topMargin=16 * mm, bottomMargin=20 * mm,
                  title="Текст выступления. Менеджер достижений", author="Клименко С.С.").build(
                      story, onFirstPage=footer, onLaterPages=footer)
print(f"Speech: {words} words; planned {seconds} seconds")
