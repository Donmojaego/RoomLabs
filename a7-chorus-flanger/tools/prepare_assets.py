"""Packs A7 CHORUS / FLANGER → ui/assets (rendu 1440 px = 2× l'éditeur 720).
python tools/prepare_assets.py <pack principal> <pack compléments>"""
import sys, json, pathlib
from PIL import Image
MAIN, COMP = map(pathlib.Path, sys.argv[1:3]); D = pathlib.Path(__file__).resolve().parent.parent / "ui" / "assets"
PL = json.loads((MAIN / "placement.json").read_text()); S = 1440 / 3000
def L(p): return Image.open(p).convert("RGBA")
def put(base, img, cx, cy, side):   # image 1400 posée en [centre x, centre y, côté] sur l'artboard 3000
    s = int(side * S); im = img.resize((s, s), Image.LANCZOS); base.alpha_composite(im, (int(cx * S - s / 2), int(cy * S - s / 2)))
for sk in "AC":
    P = PL[sk]; root = MAIN / sk
    bg = Image.new("RGBA", (3000, 3000))
    for f in P["frame_stack_back_to_front"]: bg.alpha_composite(L(root / "Châssis" / f))
    for f in sorted((root / "Écrans").glob("01_fond*.png")): bg.alpha_composite(L(f))
    bg.alpha_composite(L(COMP / sk / "surface_potards.png"))
    bg = bg.resize((1440, 1440), Image.LANCZOS)
    if sk == "A":   # sélecteur de mode : plaque + embase fixes ; ligne noire sous les potards
        put(bg, L(COMP / "A" / "mode_plaque.png"), 1500, 1430, 1250)
        put(bg, L(COMP / "A" / "mode_embase.png"), 1500, 1430, 300)
        put(bg, L(COMP / "A" / "ligne_noire.png"), 1500, 2400, 2700)
    t = P["title"]; ti = L(root / pathlib.Path(t["file"]).name).crop(tuple(t["source_alpha_bbox_ltrb"]))
    w, h = int(ti.width * t["scale"] * S), int(ti.height * t["scale"] * S); ti = ti.resize((w, h), Image.LANCZOS)
    bg.alpha_composite(ti, (int(t["left_x"] * S), int(t["center_y"] * S - h / 2)))
    bg.convert("RGB").save(D / f"a7_bg_{sk}.jpg", "JPEG", quality=88, optimize=True, progressive=True)
    ov = Image.new("RGBA", (3000, 3000))
    for f in sorted((root / "Écrans").glob("0[234]_*.png")): ov.alpha_composite(L(f))
    ov.resize((1440, 1440), Image.LANCZOS).save(D / f"a7_over_{sk}.webp", "WEBP", quality=90, method=6)
    st = Image.new("RGBA", (1400, 1400))
    for p in ["ombre", "socle", "contour_aluminium", "graduations"]: st.alpha_composite(L(root / "Potards" / f"{p}.png"))
    st.resize((300, 300), Image.LANCZOS).save(D / f"a7_kbase_{sk}.webp", "WEBP", quality=90, method=6)
    rt = Image.new("RGBA", (1400, 1400))
    for p in ["capuchon_moleté", "repère"]: rt.alpha_composite(L(root / "Potards" / f"{p}.png"))
    rt.resize((300, 300), Image.LANCZOS).save(D / f"a7_kcap_{sk}.webp", "WEBP", quality=90, method=6)
    for b in ["chorus", "flanger", "both", "bypass", "sync", "preset", "skin"]:
        for s in ["on", "off"]: L(root / "Boutons" / f"{b}_{s}.png").resize((280, 280), Image.LANCZOS).save(D / f"a7_{b}_{s}_{sk}.webp", "WEBP", quality=90, method=6)
L(COMP / "A" / "mode_levier.png").resize((300, 300), Image.LANCZOS).save(D / "a7_levier.webp", "WEBP", quality=90, method=6)
print("ok")
