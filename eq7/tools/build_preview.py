#!/usr/bin/env python3
"""Aperçu autonome de l'interface EQ7 (images intégrées). Usage : build_preview.py <sortie.html>"""
import base64, pathlib, sys
root = pathlib.Path(__file__).resolve().parent.parent
html = (root / "ui" / "index.html").read_text(encoding="utf-8")
for f in (root / "ui" / "assets").glob("*.webp"):
    html = html.replace(f"assets/{f.name}", "data:image/webp;base64," + base64.b64encode(f.read_bytes()).decode())
lic = (root.parent / "common" / "licensing" / "rl_license_ui.js").read_text(encoding="utf-8")
html = html.replace('<script src="rl_license_ui.js"></script>', "<script>" + lic + "</script>")
pathlib.Path(sys.argv[1]).write_text(html, encoding="utf-8")
