"""Extract final PDF pagination and render every page for visual inspection."""
import json
from pathlib import Path
import subprocess
from pypdf import PdfReader
from PIL import Image, ImageOps, ImageDraw

root = Path(__file__).resolve().parents[1]
audit = {}
for name in ("coursework", "user_manual"):
    pdf = root / "output" / f"{name}.pdf"
    reader = PdfReader(pdf)
    audit[name] = []
    for i, page in enumerate(reader.pages):
        text = page.extract_text()
        assert "\ufffd" not in text and "\u2212" not in text
        audit[name].append({"page": i + 1, "chars": len(text), "start": text[:100]})
    directory = root / "output/qa" / name
    directory.mkdir(parents=True, exist_ok=True)
    for old in directory.glob("*.png"):
        old.unlink()
    subprocess.run(["pdftoppm", "-png", "-scale-to", "1400", str(pdf), str(directory / "page")], check=True,
                   capture_output=True)
    images = sorted(directory.glob("page-*.png"))
    assert len(images) == len(reader.pages)
    for first in range(0, len(images), 4):
        sheet = Image.new("RGB", (1240, 1800), "#dddddd")
        draw = ImageDraw.Draw(sheet)
        for offset, path in enumerate(images[first:first+4]):
            thumb = ImageOps.contain(Image.open(path), (606, 866))
            x, y = (offset % 2) * 620 + 7, (offset // 2) * 900 + 25
            sheet.paste(thumb, (x, y))
            draw.text((x, y-18), f"{name} / {path.stem}", fill="black")
        sheet.save(directory / f"sheet-{first//4+1}.png")
    print(name, len(reader.pages), "pages")
    for row in audit[name]:
        print(row["page"], row["chars"], row["start"].replace("\n", " ")[:72])
assert 25 <= len(audit["coursework"]) <= 40
assert len(audit["user_manual"]) >= 8
(root / "output/page-audit.json").write_text(json.dumps(audit, ensure_ascii=False, indent=2), encoding="utf-8")
