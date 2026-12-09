"""Convertit le pack SIFLOR (PNG 1400 px, SVG) en assets de l'interface : python tools/prepare_assets.py <dossier SIFLOR_Audio_Pack/assets>"""
import re, sys, pathlib
from PIL import Image
src = pathlib.Path(sys.argv[1]); D = pathlib.Path(__file__).resolve().parent.parent / "ui" / "assets"
for s, d in [("birds/Martin_Pecheur_1400.png", "sf_bird_martin.webp"), ("birds/Canari_1400.png", "sf_bird_canari.webp"),
             ("birds/Voliere_1400.png", "sf_bird_voliere.webp"), ("indicators/Sifflet_1400.png", "sf_sifflet.webp")]:
    im = Image.open(src / s).convert("RGBA"); im = im.crop(im.getbbox()); im.thumbnail((520, 520), Image.LANCZOS); im.save(D / d, "WEBP", quality=88, method=6)
for t, k in [("Martin_Pecheur", "martin"), ("Canari", "canari"), ("Voliere", "voliere")]:
    s = (src / f"controls/{t}_Threshold_1400.svg").read_text()
    s = re.sub(r'<text.*?</text>', '', s); s = re.sub(r'<path d="M700 270 A[^>]*/>', '', s); s = re.sub(r'<path d="M700 700 L[^>]*/>', '', s)
    s = re.sub(r'<circle cx="700" cy="700" r="30"[^>]*/>', '', s)
    s = s.replace('width="1400" height="1400" viewBox="0 0 1400 1400"', 'width="1000" height="1000" viewBox="200 200 1000 1000"')
    (D / f"sf_knob_{k}.svg").write_text(s)
