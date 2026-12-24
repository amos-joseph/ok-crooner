"""Turn docs/guide.md into docs/guide.html: one file with the pictures inside, for the release download.

    python3 -m pip install markdown
    python3 tools/make-guide.py
"""
import base64
import pathlib
import re

import markdown

docs = pathlib.Path(__file__).resolve().parent.parent / "docs"
html = markdown.markdown((docs / "guide.md").read_text("utf-8"), extensions=["tables", "toc"])
html = re.sub(r'src="(images/[^"]+)"', lambda m: 'src="data:image/png;base64,' + base64.b64encode((docs / m[1]).read_bytes()).decode() + '"', html)
style = """body{font:16px/1.55 "Segoe UI",system-ui,sans-serif;max-width:52rem;margin:2rem auto;padding:0 1rem;color:#222;background:#fff}
img{max-width:100%;border-radius:6px}table{border-collapse:collapse;margin:1rem 0}td,th{border:1px solid #ccc;padding:.35rem .6rem;text-align:left;vertical-align:top}
code{background:#eee;padding:.1rem .3rem;border-radius:3px}h2{margin-top:2.2rem;border-bottom:1px solid #ddd}
@media(prefers-color-scheme:dark){body{background:#222;color:#ddd}td,th{border-color:#555}code{background:#333}h2{border-color:#444}a{color:#ffa54c}}"""
(docs / "guide.html").write_text(f'<!doctype html>\n<html lang="en">\n<meta charset="utf-8">\n<meta name="viewport" content="width=device-width">\n'
                                 f"<title>OK Crooner guide</title>\n<style>{style}</style>\n{html}\n</html>\n", "utf-8", newline="\n")
