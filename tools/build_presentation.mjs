// Editable slides based on the supplied ISHITR layout. Called by artifactSession.
export function buildPresentation(presentation, data) {
  // Keep the imported theme/layouts/assets, and rebuild slide content on each call.
  presentation.slides.keep([]);
  const layout = presentation.layouts.items.find(item => item.name === "Узкий заголовок");
  const textBox = (slide, name, text, top, height, size = "18pt", color = "#000000") => {
    const shape = slide.shapes.add({
      geometry: "textbox", name,
      position: { left: 88, top, width: 1159, height },
      fill: "none", line: { fill: "none", width: 0 },
      text: { text, style: { fontFamily: "Verdana", fontSize: size, color, insets: 0 } }
    });
    shape.text.insets = 0;
    return shape;
  };
  const cover = presentation.slides.add();
  cover.setLayout(presentation.layouts.items.find(item => item.name === "Титульный слайд"));
  cover.placeholders.addFromLayout();
  cover.placeholders.getItem("title").text = data.title;
  cover.placeholders.getItem("subtitle").text = data.subtitle;
  cover.placeholders.getItem("Текст 16").text = data.author;
  cover.placeholders.getItem("Текст 13").text = "Курсовой проект, 2026";
  cover.speakerNotes.text = data.slides[0].notes;
  for (let i = 1; i < data.slides.length; ++i) {
    const item = data.slides[i];
    const slide = presentation.slides.add();
    slide.setLayout(layout);
    slide.placeholders.addFromLayout();
    slide.placeholders.getItem("title").text = item.title;
    slide.placeholders.getItem("2").text = item.body ?? "";
    if (item.code) textBox(slide, "Фрагмент кода", item.code, 195, 260);
    if (item.table) {
      const table = slide.tables.add({
        rows: item.table.length, columns: 2,
        left: 88, top: 183, width: 1159, height: 330,
        columnWidths: [445, 714], values: item.table
      });
      table.borders.assign({ fill: "#CCCCCC", width: 1 });
      for (let r = 0; r < item.table.length; ++r) {
        for (let c = 0; c < 2; ++c) {
          const cell = table.getCell(r, c);
          cell.fill = r === 0 ? "#EEEEEE" : "#FFFFFF";
          cell.text.style = {fontFamily: "Verdana", fontSize: "18pt", color: "#000000", bold: r === 0};
        }
      }
    }
    if (item.caption) textBox(slide, "Пояснение", item.caption, item.table ? 550 : 485, 65, "18pt", "#555555");
    if (item.bodyBelow) textBox(slide, "Подробности", item.bodyBelow, 565, 100);
    const number = textBox(slide, "Номер слайда", String(i + 1), 678, 24, "12pt", "#777777");
    number.position = {left: 1195, top: 678, width: 50, height: 24};
    slide.speakerNotes.text = item.notes + "\n\nИсточники: исходный код проекта; output/validation.json; " +
      "https://github.com/kla1m3n/kursach-proga/actions/runs/50741352128 .";
  }
  return {slides: presentation.slides.items.length};
}
