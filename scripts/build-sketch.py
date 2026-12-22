"""Pack the firmware as an Arduino IDE sketch: dist/smart-field-monitoring.zip"""

import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
NAME = "smart-field-monitoring"
RAW_END = ')HTML"'

page = (ROOT / "web/index.html").read_text(encoding="utf-8")
if RAW_END in page:
    raise SystemExit(f"web/index.html must not contain {RAW_END}")

files = {path.name: path.read_text(encoding="utf-8") for path in (ROOT / "src").iterdir()}
files[f"{NAME}.ino"] = "// Kod main.cpp dosyasında, ayarlar config.h dosyasında.\n"
# PlatformIO sayfayı bu sembol adıyla gömer; Arduino IDE gömemediği için sembolü burada tanımlıyoruz.
files["page.cpp"] = (
    'extern const char INDEX_HTML[] asm("_binary_web_index_html_start");\n'
    f'const char INDEX_HTML[] = R"HTML({page}{RAW_END};\n'
)

target = ROOT / "dist" / f"{NAME}.zip"
target.parent.mkdir(exist_ok=True)
with zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED) as archive:
    for name, content in sorted(files.items()):
        archive.writestr(f"{NAME}/{name}", content)
print(target)
