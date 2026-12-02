#!/usr/bin/env python3
"""Aperçu autonome de l'interface (images intégrées + bibliothèque d'exemple). Usage : build_preview.py <library.json> <sortie.html>"""
import base64, json, pathlib, sys
root = pathlib.Path(__file__).resolve().parent.parent
html = (root / "ui" / "index.html").read_text(encoding="utf-8")
for f in (root / "ui" / "assets").glob("*.webp"):
    html = html.replace(f"assets/{f.name}", "data:image/webp;base64," + base64.b64encode(f.read_bytes()).decode())
lic = (root.parent / "common" / "licensing" / "rl_license_ui.js").read_text(encoding="utf-8")
html = html.replace('<script src="rl_license_ui.js"></script>', "<script>" + lic + "</script>")
lib = json.loads(pathlib.Path(sys.argv[1]).read_text(encoding="utf-8"))
for l in lib["loops"]: l["id"] = "Starter/" + l["id"]; l["family"] = "Starter/" + l["family"]
for f in lib["families"]: f["name"] = f["id"]; f["id"] = "Starter/" + f["id"]; f["pack"] = "Starter"
lib = {"packs": [{"name": lib["name"], "folder": "LOOPY_Starter", "loops": len(lib["loops"])}], "families": lib["families"], "loops": lib["loops"], "root": "(aperçu)"}
html = html.replace("<script>\n\"use strict\";", "<script>window.LOOPY_PREVIEW_LIB=" + json.dumps(lib, ensure_ascii=False) + ";</script>\n<script>\n\"use strict\";", 1)
pathlib.Path(sys.argv[2]).write_text(html, encoding="utf-8")
