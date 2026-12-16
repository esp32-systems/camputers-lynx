#
#   textpdf.py <output.pdf> <input.pdf | image directory>
#
#   OCRs every page (tesseract, hOCR) and writes a PDF of the same page sizes holding only
#   the recognised text, each line placed where it was on the scan, with no image layer.
#
import sys, os, re, glob, subprocess, tempfile, html
from concurrent.futures import ThreadPoolExecutor
from reportlab.pdfgen import canvas
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont

DPI = 300
FONT = "Text"
for path in ["/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", "/usr/share/fonts/TTF/DejaVuSans.ttf"]:
    if os.path.exists(path):
        pdfmetrics.registerFont(TTFont(FONT, path)); break
else:
    FONT = "Helvetica"

def pages_from_pdf(pdf, work):
    subprocess.run(["pdftoppm", "-r", str(DPI), "-gray", "-png", pdf, os.path.join(work, "p")], check=True)
    return sorted(glob.glob(os.path.join(work, "p*.png")))

def pages_from_images(folder, work):
    files = sorted(f for f in glob.glob(os.path.join(folder, "*")) if re.search(r"\.(jpe?g|png)$", f, re.I))
    cover = [f for f in files if "cover" in os.path.basename(f).lower()]
    return cover + [f for f in files if f not in cover]                  # The cover first.

def image_size(path):
    out = subprocess.run(["identify", "-format", "%w %h %x %y %U", path + "[0]"], capture_output=True, text=True).stdout.split()
    w, h = int(out[0]), int(out[1])
    try:
        dpi = float(out[2]) if out[4] == "PixelsPerInch" else float(out[2]) * 2.54
    except (ValueError, IndexError):
        dpi = 0
    return w, h, dpi

def ocr(path):
    base = path + ".ocr"
    if not os.path.exists(base + ".hocr"):
        subprocess.run(["tesseract", path, base, "-l", "eng", "--psm", "3", "hocr"],
                       capture_output=True, env=dict(os.environ, OMP_THREAD_LIMIT="1"))
    return open(base + ".hocr", encoding="utf-8").read()

LINE = re.compile(r"<span class='(?:ocr_line|ocr_caption|ocr_header|ocr_textfloat)'[^>]*title=\"bbox (\d+) (\d+) (\d+) (\d+)[^\"]*\"[^>]*>(.*?)</span>\s*(?=<span class='(?:ocr_line|ocr_caption|ocr_header|ocr_textfloat)'|</p>)", re.S)
WORD = re.compile(r"<span class='ocrx_word'[^>]*title='bbox (\d+) (\d+) (\d+) (\d+)[^']*'[^>]*>(.*?)</span>", re.S)

def lines(hocr):
    for m in LINE.finditer(hocr):
        x0, y0, x1, y1 = map(int, m.group(1, 2, 3, 4))
        words = [(int(w.group(1)), html.unescape(re.sub(r"<[^>]+>", "", w.group(5))).strip()) for w in WORD.finditer(m.group(5))]
        text = " ".join(t for _, t in words if t)
        if text:
            yield x0, y0, x1, y1, text

def main():
    out, src = sys.argv[1], sys.argv[2]
    with tempfile.TemporaryDirectory(dir=os.environ.get("TMPDIR")) as work:
        pages = pages_from_images(src, work) if os.path.isdir(src) else pages_from_pdf(src, work)
        with ThreadPoolExecutor(os.cpu_count()) as pool:
            hocrs = list(pool.map(ocr, pages))
        c = canvas.Canvas(out)
        c.setTitle(os.path.splitext(os.path.basename(out))[0])
        for path, hocr in zip(pages, hocrs):
            w, h, dpi = image_size(path)
            if os.path.isdir(src):                                          # Photographs : A4 wide.
                scale = 72.0 * 8.27 / w
            else:                                                           # Rendered at DPI.
                scale = 72.0 / DPI
            pw, ph = w * scale, h * scale
            c.setPageSize((pw, ph))
            for x0, y0, x1, y1, text in lines(hocr):
                size = max(4.0, (y1 - y0) * scale * 0.85)
                width = pdfmetrics.stringWidth(text, FONT, size)
                t = c.beginText()
                t.setFont(FONT, size)
                if width > 0:
                    t.setHorizScale(max(50.0, min(200.0, 100.0 * (x1 - x0) * scale / width)))
                t.setTextOrigin(x0 * scale, ph - y1 * scale + (y1 - y0) * scale * 0.2)
                t.textOut(text)
                c.drawText(t)
            c.showPage()
        c.save()
    print(out, len(pages), "pages")

main()
