"""Makes one file of each web page, for linking it into the firmware.

The pages in web/ are split into several scripts and style sheets. The radio
serves each page as a single file, so this puts them into the page itself:

    <link rel="stylesheet" href="index/style.css">   ->  <style>...</style>
    <script src="index/main.js"></script>            ->  <script>...</script>

The indentation goes, as it would take a sixth of the flash the pages need.

PlatformIO runs it before every build (extra_scripts in platformio.ini). It
also runs on its own:  python tools/build_web.py
"""

import re
from pathlib import Path

PAGES = ("index.html", "stations.html")

STYLE_SHEET = re.compile(r'<link rel="stylesheet" href="([^"]+)">')
SCRIPT = re.compile(r'<script src="([^"]+)"></script>')
INDENTATION = re.compile(r"^[ \t]+", re.MULTILINE)
COMMENT = re.compile(r"<!--.*?-->\n?", re.DOTALL)


def bundle(page):
    """The text of a page with everything it refers to put into it."""

    def embed(tag):
        def replacement(match):
            text = (page.parent / match[1]).read_text(encoding="utf-8")
            if f"</{tag}" in text:
                raise ValueError(f"{match[1]} must not contain </{tag}")
            return f"<{tag}>\n{INDENTATION.sub('', text)}</{tag}>"

        return replacement

    html = COMMENT.sub("", page.read_text(encoding="utf-8"))
    html = STYLE_SHEET.sub(embed("style"), html)
    return SCRIPT.sub(embed("script"), html)


def build(project):
    target = project / ".pio" / "web"
    target.mkdir(parents=True, exist_ok=True)
    for name in PAGES:
        html = bundle(project / "web" / name).encode("utf-8")
        output = target / name
        # An unchanged file is left alone, so that nothing is linked again
        if not output.exists() or output.read_bytes() != html:
            output.write_bytes(html)


if __name__ == "__main__":
    build(Path(__file__).resolve().parent.parent)
else:  # run by PlatformIO, which knows the folder and does not set __file__
    Import("env")  # noqa: F821
    build(Path(env["PROJECT_DIR"]))  # noqa: F821
