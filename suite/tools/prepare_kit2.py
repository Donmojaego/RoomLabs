#!/usr/bin/env python3
"""Kit VST FX édition 2 (Full HD) -> assets/_kit2/*.webp pour l'interface WebView.
Usage : tools/prepare_kit2.py <dossier du kit décompressé> [finitions…]
Fonds 1920x1080 gardés à leur définition (WebP q88) : nets jusqu'à 200 % sur un éditeur de 960 x 540.
Molette : 4 couches 512 -> 320 px (pivot au centre) ; boutons 512x208 -> 320x130 ; interrupteurs 256 -> 160."""
import pathlib, sys
from PIL import Image
KIT = pathlib.Path(sys.argv[1]); OUT = pathlib.Path(__file__).resolve().parent.parent / "assets" / "_kit2"; OUT.mkdir(parents=True, exist_ok=True)
FIN = sys.argv[2:] or ["vert", "studio_noir", "pocket_blanc"]
SIZES = {"fond_full": None, "fond_pocket": None, "molette": 320, "ombre_contact": 320, "graduations": 320, "repere_rotatif": 320,
         "bouton_off": (320, 130), "bouton_hover": (320, 130), "bouton_on": (320, 130),
         "interrupteur_off": 160, "interrupteur_hover": 160, "interrupteur_on": 160,
         "ecran_large": (960, 244), "ecran_compact": (792, 207), "vu_ecran": (84, 244), "vu_ecran_compact": (75, 207)}
tot = 0
for fin in FIN:
    for name, sz in SIZES.items():
        src = KIT / "assets" / fin / f"{name}.png"
        if not src.exists(): continue
        im = Image.open(src)
        if sz: im = im.resize((sz, sz) if isinstance(sz, int) else sz, Image.LANCZOS)
        dst = OUT / f"k2_{fin}_{name}.webp"
        im.save(dst, "WEBP", quality=88 if name.startswith("fond") else 92, method=6)
        tot += dst.stat().st_size
    rk = KIT / "assets" / "room_rack" / fin            # Room Rack : bandeau 1920x224 + onglets 512x208
    for name, sz in {"bandeau": None, "onglet_off": (320, 130), "onglet_hover": (320, 130), "onglet_on": (320, 130)}.items():
        src = rk / f"{name}.png"
        if not src.exists(): continue
        im = Image.open(src)
        if sz: im = im.resize(sz, Image.LANCZOS)
        dst = OUT / f"k2_{fin}_{name}.webp"; im.save(dst, "WEBP", quality=90, method=6); tot += dst.stat().st_size
print(f"{len(list(OUT.glob('*.webp')))} fichiers, {tot / 1e6:.1f} Mo")
