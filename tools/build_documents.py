"""Build the coursework PDFs from source text and actual measured result files.

Run with Python that has reportlab installed. Text lives in report_content.py.
"""
import csv
import json
from collections import defaultdict
from pathlib import Path
import statistics
from xml.sax.saxutils import escape

from reportlab.lib import colors
from reportlab.lib.enums import TA_CENTER, TA_JUSTIFY, TA_LEFT, TA_RIGHT
from reportlab.lib.styles import ParagraphStyle
from reportlab.lib.units import mm
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.platypus import (
    BaseDocTemplate, Frame, PageTemplate, Paragraph, Spacer, PageBreak,
    Table, TableStyle, Preformatted, KeepTogether,
)
from reportlab.platypus.tableofcontents import TableOfContents
from reportlab.graphics.shapes import Drawing, Rect, String, Line, Polygon
from report_content import REPORT, MANUAL, SOURCES

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "output"
OUT.mkdir(exist_ok=True)
FONT = Path("C:/Windows/Fonts")
pdfmetrics.registerFont(TTFont("TNR", str(FONT / "times.ttf")))
pdfmetrics.registerFont(TTFont("TNR-Bold", str(FONT / "timesbd.ttf")))
pdfmetrics.registerFont(TTFont("Mono", str(FONT / "consola.ttf")))
pdfmetrics.registerFontFamily("TNR", normal="TNR", bold="TNR-Bold", italic="TNR", boldItalic="TNR-Bold")
WIDTH, HEIGHT = 210 * mm, 297 * mm
LEFT, RIGHT, TOP, BOTTOM = 30 * mm, 15 * mm, 20 * mm, 20 * mm
TEXT_WIDTH = WIDTH - LEFT - RIGHT
BODY = ParagraphStyle("body", fontName="TNR", fontSize=14, leading=21,
                      alignment=TA_JUSTIFY, firstLineIndent=12.5 * mm, spaceAfter=3)
HEADING = ParagraphStyle("chapter", fontName="TNR-Bold", fontSize=14, leading=21,
                         spaceAfter=16, keepWithNext=True)
CENTER = ParagraphStyle("center", parent=BODY, alignment=TA_CENTER, firstLineIndent=0)
SMALL = ParagraphStyle("small", fontName="TNR", fontSize=11, leading=14)
CODE = ParagraphStyle("code", fontName="Mono", fontSize=9, leading=12,
                      leftIndent=5, spaceBefore=5, spaceAfter=8)
CAPTION = ParagraphStyle("caption", fontName="TNR", fontSize=12, leading=16,
                         spaceBefore=7, spaceAfter=7, alignment=TA_CENTER)
TABLE_TEXT = ParagraphStyle("table", fontName="TNR", fontSize=11, leading=14)
coverage = json.loads((OUT / "coverage.json").read_text(encoding="utf-8"))
rows = list(csv.DictReader((OUT / "benchmark.csv").open(encoding="utf-8-sig")))
groups = defaultdict(list)
for row in rows:
    groups[row["scenario"]].append(row)
medians = {name: statistics.median(int(r["microseconds"]) for r in items) for name, items in groups.items()}

def p(text, style=BODY):
    return Paragraph(escape(text), style)

def code(text):
    return Preformatted(text, CODE, maxLineLength=96)

def table(data, widths=None):
    items = [[p(str(cell), TABLE_TEXT) for cell in row] for row in data]
    obj = Table(items, colWidths=widths, repeatRows=1, hAlign="LEFT")
    obj.setStyle(TableStyle([
        ("BACKGROUND", (0, 0), (-1, 0), colors.HexColor("#eeeeee")),
        ("FONTNAME", (0, 0), (-1, 0), "TNR-Bold"),
        ("BOX", (0, 0), (-1, -1), 0.6, colors.black),
        ("INNERGRID", (0, 0), (-1, -1), 0.3, colors.grey),
        ("VALIGN", (0, 0), (-1, -1), "TOP"),
        ("LEFTPADDING", (0, 0), (-1, -1), 5), ("RIGHTPADDING", (0, 0), (-1, -1), 5),
        ("TOPPADDING", (0, 0), (-1, -1), 3), ("BOTTOMPADDING", (0, 0), (-1, -1), 3),
    ]))
    return obj

def footer(canvas, doc):
    canvas.saveState()
    canvas.setFont("TNR", 12)
    if doc.page > 1 or getattr(doc, "manual", False):
        canvas.drawCentredString(WIDTH / 2, 12 * mm, str(doc.page))
    canvas.restoreState()

class Document(BaseDocTemplate):
    def __init__(self, path, manual=False):
        super().__init__(str(path), pagesize=(WIDTH, HEIGHT), leftMargin=LEFT, rightMargin=RIGHT,
                         topMargin=TOP, bottomMargin=BOTTOM,
                         title="Менеджер достижений на C++", author="Клименко Станислав Сергеевич")
        self.manual = manual
        self.addPageTemplates(PageTemplate("normal", [Frame(LEFT, BOTTOM, TEXT_WIDTH, HEIGHT-TOP-BOTTOM,
                                                           leftPadding=0, rightPadding=0,
                                                           topPadding=0, bottomPadding=0)], onPage=footer))
    def afterFlowable(self, obj):
        if isinstance(obj, Paragraph) and obj.style.name == "chapter":
            text = obj.getPlainText()
            if text == "СОДЕРЖАНИЕ" or text.endswith("продолжение"):
                return
            key = "chapter_" + str(self.seq.nextf("head"))
            self.canv.bookmarkPage(key)
            self.canv.addOutlineEntry(text, key, level=0)
            self.notify("TOCEntry", (0, text, self.page, key))

def arrow(drawing, x1, y1, x2, y2):
    drawing.add(Line(x1, y1, x2, y2, strokeColor=colors.black))
    if y1 == y2:
        drawing.add(Polygon([x2, y2, x2-6, y2+3, x2-6, y2-3], fillColor=colors.black))
    else:
        drawing.add(Polygon([x2, y2, x2-3, y2+6, x2+3, y2+6], fillColor=colors.black))

def architecture():
    d = Drawing(TEXT_WIDTH, 112)
    labels = ["CLI / tests", "Manager", "JSON store", "JSON file"]
    for i, label in enumerate(labels):
        x = i * 120
        d.add(Rect(x, 58, 103, 36, fillColor=colors.HexColor("#f4f4f4"), strokeColor=colors.black))
        d.add(String(x+51, 72, label, fontName="TNR", fontSize=12, textAnchor="middle"))
        if i < 3: arrow(d, x+103, 76, x+119, 76)
    arrow(d, 171, 58, 171, 34)
    d.add(Rect(120, 8, 103, 26, fillColor=colors.HexColor("#f4f4f4"), strokeColor=colors.black))
    d.add(String(171, 17, "Achievement", fontName="TNR", fontSize=12, textAnchor="middle"))
    return d

def cas():
    return table([
        ["Шаг", "Поток A", "Поток B"],
        ["1", "Правило выполнено", "Правило выполнено"],
        ["2", "CAS false -> true: успех", "CAS false -> true: отказ"],
        ["3", "unlock_count += 1", "Повторной выдачи нет"],
    ], [40, 210, TEXT_WIDTH-250])

def bar_chart(names, labels, height=176):
    d = Drawing(TEXT_WIDTH, height)
    x0 = 166
    maximum = max(medians[n] for n in names)
    for i, (name, label) in enumerate(zip(names, labels)):
        y = height - 23 - i * 26
        bar_width = (TEXT_WIDTH - x0 - 57) * medians[name] / maximum
        d.add(String(x0-8, y+4, label, fontName="TNR", fontSize=11, textAnchor="end"))
        d.add(Rect(x0, y, max(bar_width, 1), 15, fillColor=colors.HexColor("#555555"), strokeColor=None))
        d.add(String(x0+bar_width+6, y+4, f"{medians[name]:g}", fontName="TNR", fontSize=10))
    d.add(String(x0, 3, "Медиана времени, мкс", fontName="TNR", fontSize=10))
    return d

def extra(tag, manual=False):
    if tag == "rules":
        return [code("static_assert(!check(KillCount<100>{}, Stats{99, 0}));\nstatic_assert( check(KillCount<100>{}, Stats{100, 0}));")]
    if tag == "architecture":
        return [architecture(), p("Рисунок 1 - Путь данных и основные части программы", CAPTION)]
    if tag == "cas": return [p("Таблица 1 - Конкуренция за однократное открытие", CAPTION), cas()]
    if tag == "json":
        return [code('{"achievements": [{\n  "id": "killer_100", "name": "Killer",\n  "description": "Defeat 100 enemies",\n  "criteria": "KillCount >= 100",\n  "state": {"kills": "42", "best_seconds": "0",\n            "unlocked": "false", "unlock_count": "0"}\n}]}')]
    if tag == "coverage":
        data = [["Модуль", "Покрыто / всего", "%"]]
        modules = defaultdict(lambda: [0, 0])
        for r in coverage["files"]:
            name = r["file"]
            if "/containers/" in name:
                module = "Контейнеры"
            elif "/memory/" in name:
                module = "Память и указатели"
            elif name.startswith("include/"):
                module = "Модель, каталог и правила"
            elif name.startswith("src/persistence/"):
                module = "JSON-хранилище"
            elif name.startswith("apps/"):
                module = "Консольный интерфейс"
            else:
                module = "Менеджер"
            modules[module][0] += r["covered"]
            modules[module][1] += r["total"]
        for module, (covered, total) in modules.items():
            data.append([module, f"{covered} / {total}", round(100 * covered / total, 2)])
        data.append(["Всего", f'{coverage["covered"]} / {coverage["total"]}', coverage["percent"]])
        return [p("Таблица 2 - Покрытие исполняемых строк gcov", CAPTION), table(data, [300, 100, TEXT_WIDTH-400])]
    if tag == "benchmark_table":
        data = [["Сценарий", "Медиана, мкс", "Обычные new"]]
        for name in groups:
            counts = [int(r["ordinary_new_calls"]) for r in groups[name]]
            data.append([name, f"{medians[name]:g}", f"{statistics.median(counts):g}"])
        return [p("Таблица 3 - Пять прогонов на Windows, GCC 15.2.0", CAPTION), table(data, [270, 100, TEXT_WIDTH-370])]
    if tag == "charts":
        return [bar_chart(["std_vector", "my_vector", "std_list", "my_list_std_allocator", "my_list_pool", "my_vector_arena"],
                          ["std::vector", "MyVector", "std::list", "MyList / std", "MyList / pool", "MyVector / arena"], 178),
                p("Рисунок 2 - Заполнение и обход 10 000 элементов", CAPTION),
                bar_chart([f"events_{n}_threads" for n in [1,2,4,8]], [f"{n} поток(а)" for n in [1,2,4,8]], 126),
                p("Рисунок 3 - Обработка 8000 событий", CAPTION)]
    if tag == "manual_catalog":
        return [table([["ID", "Условие"], ["first_kill", "Не менее 1 убийства"], ["killer_100", "Не менее 100 убийств"],
                       ["speedrunner", "Завершить уровень за 120 секунд или быстрее"]], [155, TEXT_WIDTH-155])]
    if tag == "manual_build":
        return [code("python -m pip install 'conan>=2,<3' ninja\nconan profile detect --force\nconan install . -of deps -s build_type=Debug \\\n  -s compiler.cppstd=23 \\\n  -c tools.cmake.cmaketoolchain:generator=Ninja --build=missing\ncmake -S . -B build-conan -G Ninja -DCMAKE_BUILD_TYPE=Debug \\\n  \"-DCMAKE_TOOLCHAIN_FILE=deps/build/Debug/generators/conan_toolchain.cmake\" \\\n  -DACH_OFFLINE_DEPS=OFF\ncmake --build build-conan --parallel 4\nctest --test-dir build-conan --output-on-failure"),
                p("В PowerShell вводите каждую команду одной строкой. Знак \\ выше обозначает продолжение строки в bash; при копировании в PowerShell уберите его и соедините строки.", SMALL)]
    if tag == "manual_first":
        return [code('.\\build-release\\achievements.exe help\n.\\build-release\\achievements.exe --state demo.json reset\n.\\build-release\\achievements.exe --state demo.json list')]
    if tag == "manual_events":
        return [code('.\\build-release\\achievements.exe --state demo.json event kill 99\n.\\build-release\\achievements.exe --state demo.json event kill\n.\\build-release\\achievements.exe --state demo.json event kill\n.\\build-release\\achievements.exe --state demo.json event complete 120\n.\\build-release\\achievements.exe --state demo.json list')]
    if tag == "manual_save":
        return [code('.\\build-release\\achievements.exe --state demo.json save backup.json\n.\\build-release\\achievements.exe --state demo.json reset\n.\\build-release\\achievements.exe --state demo.json load backup.json')]
    if tag == "manual_shell":
        return [code('.\\build-release\\achievements.exe --state demo.json shell\n> event kill 100\n> list\n> save backup.json\n> quit')]
    if tag == "manual_errors":
        return [table([["Сообщение", "Что проверить"], ["Expected a positive integer", "Целое положительное число без суффиксов"],
                       ["Unknown command", "Написание команды и число аргументов"], ["Temporary file already exists", "Оставшийся .tmp и другие запуски"]],
                      [225, TEXT_WIDTH-225])]
    if tag == "manual_check":
        return [code('ctest --test-dir build --output-on-failure\npython tools/test_cli.py build/achievements.exe\npython tools/coverage.py\n.\\build-release\\ach_benchmark.exe')]
    return []

def title_page():
    items = [p("Министерство науки и высшего образования Российской Федерации", CENTER),
             p("Национальный исследовательский<br/>Томский политехнический университет".replace("<br/>", " "), CENTER),
             p("Инженерная школа информационных технологий и робототехники", CENTER),
             p("Отделение информационных технологий", CENTER), Spacer(1, 35 * mm),
             p("ПОЯСНИТЕЛЬНАЯ ЗАПИСКА", CENTER),
             p("к курсовому проекту по дисциплине «Программирование на C++»", CENTER),
             Spacer(1, 9 * mm),
             p("Менеджер достижений с сериализацией в JSON через Boost.PropertyTree и проверкой условий через constexpr", CENTER),
             p("Вариант 15", CENTER), Spacer(1, 26 * mm)]
    right = ParagraphStyle("signatures", parent=BODY, alignment=TA_LEFT, leftIndent=65*mm, firstLineIndent=0)
    items += [p("Выполнил: Клименко Станислав Сергеевич", right), p("Группа: 8В51Т", right),
              p("Проверил: Лебедев А.С.", right), Spacer(1, 25 * mm), p("Томск 2026", CENTER), PageBreak()]
    return items

story = title_page()
story.append(p("СОДЕРЖАНИЕ", HEADING))
toc = TableOfContents()
toc.levelStyles = [ParagraphStyle("toc", fontName="TNR", fontSize=14, leading=19, spaceBefore=0, firstLineIndent=0)]
toc.tableStyle = TableStyle([("VALIGN", (0,0), (-1,-1), "TOP"), ("TOPPADDING", (0,0), (-1,-1), 0),
                            ("BOTTOMPADDING", (0,0), (-1,-1), 0), ("LEFTPADDING", (0,0), (-1,-1), 0)])
toc.dotsMinLevel = 0
story.extend([toc, PageBreak()])
for section in REPORT:
    title, paragraphs, *tag = section
    story.append(p(title, HEADING))
    story.extend(p(text) for text in paragraphs)
    if tag: story.extend(extra(tag[0]))
    story.append(PageBreak())
story.append(p("СПИСОК ИСПОЛЬЗОВАННЫХ ИСТОЧНИКОВ", HEADING))
for i, source in enumerate(SOURCES, 1):
    if i == 6:
        story.append(PageBreak())
        story.append(p("Список использованных источников продолжение", HEADING))
    style = ParagraphStyle(f"source{i}", parent=BODY, firstLineIndent=0, spaceAfter=12,
                           splitLongWords=True, alignment=TA_LEFT)
    story.append(p(f"{i}. {source}", style))
Document(OUT / "coursework.pdf").multiBuild(story)

manual = []
for i, section in enumerate(MANUAL):
    if i:
        manual.append(PageBreak())
    else:
        manual.extend([p("МЕНЕДЖЕР ДОСТИЖЕНИЙ", CENTER), p("Руководство пользователя", CENTER),
                       p("Вариант 15 | Клименко С.С. | 8В51Т | Томск 2026", SMALL), Spacer(1, 10)])
    title, paragraphs, tag = section
    manual.append(p(title, HEADING))
    manual.extend(p(text) for text in paragraphs)
    manual.extend(extra(tag, manual=True))
Document(OUT / "user_manual.pdf", manual=True).build(manual)

# Also keep plain-text content editable without requiring PDF editing software.
report_text = "МЕНЕДЖЕР ДОСТИЖЕНИЙ\nПояснительная записка\nКлименко С.С., 8В51Т\n\n"
report_text += "\n\n".join(s[0] + "\n\n" + "\n\n".join(s[1]) for s in REPORT)
report_text += "\n\nСПИСОК ИСТОЧНИКОВ\n" + "\n\n".join(f"{i}. {s}" for i, s in enumerate(SOURCES, 1))
(OUT / "coursework_text.txt").write_text(report_text, encoding="utf-8")
(OUT / "user_manual_text.txt").write_text("\n\n".join(s[0]+"\n\n"+"\n\n".join(s[1]) for s in MANUAL), encoding="utf-8")
print("Created", OUT / "coursework.pdf", "and", OUT / "user_manual.pdf")
