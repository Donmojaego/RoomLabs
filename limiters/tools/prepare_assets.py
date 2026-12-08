#!/usr/bin/env python3
"""Prépare les images des L7 / L701 à partir du pack « L7_L701_Asset_Pack_HQ » (calques 1220 × 1290 alignés).
Usage : python3 tools/prepare_assets.py <dossier du pack>
Sorties : ui/assets/<layout>_bg.webp (fond aplati : plaque, reflets, vis, vumètre, pistes de fader sans capuchon, bouton LAYOUT),
          ui/assets/<layout>_<pièce>.webp (pièces animées recadrées) et ui/assets/layouts.json (positions dans le canevas)."""
import json, sys, pathlib
from PIL import Image
import numpy as np

PACK = pathlib.Path(sys.argv[1]); OUT = pathlib.Path(__file__).resolve().parent.parent / "ui" / "assets"; OUT.mkdir(parents=True, exist_ok=True)
LAYOUTS = [
    ("l7_cyan",   "L7",   "L7/Layout_01_Graphite_Cyan",    "Graphite_Cyan",  "#2fe6ff"),
    ("l7_blue",   "L7",   "L7/Layout_02_Graphite_Blue",    "Graphite_Blue",  "#2f8bff"),
    ("l7_red",    "L7",   "L7/Layout_03_Graphite_Red",     "Graphite_Red",   "#ff3434"),
    ("l7_orange", "L7",   "L7/Layout_04_Angular_Orange",   "Angular_Orange", "#ff9a1a"),
    ("l701_beige","L701", "L701/Layout_01_Beige_Analog",   "Beige_Analog",   "#ffae3a"),
    ("l701_orange","L701","L701/Layout_02_Angular_Orange", "Angular_Orange", "#ff9a1a"),
]
# capuchon des faders (repère du canevas), relevé sur les planches : (x0, y0, x1, y1), haut et bas de la fente
CAP = {"L7": ((222, 784, 273, 854), 722, 952), "L701_Angular_Orange": ((224, 800, 267, 855), 742, 936), "L701_Beige_Analog": ((221, 801, 270, 862), 728, 942)}
q = lambda p: Image.open(p).convert("RGBA")

def save(im, name, box=None):
    if box: im = im.crop(box)
    im.save(OUT / name, "WEBP", quality=88, method=6)

def erase_cap(im, cap, top, bottom, dx):
    a = np.array(im); x0, y0, x1, y1 = cap; x0 += dx; x1 += dx
    src = a[y0 - 6, x0 - 2:x1 + 2].copy()
    for y in range(y0 - 4, bottom + 2): a[y, x0 - 2:x1 + 2] = src      # fente vide, recopiée au-dessus du capuchon
    return Image.fromarray(a, "RGBA")

def clean_segments(im):
    """L'écran de la planche contient une lecture de démonstration : on repère l'intérieur sombre de l'écran,
    que l'interface recouvre entièrement par son propre affichage calculé (fond, échelle, segments)."""
    import cv2
    a = np.array(im); lum = a[..., :3].mean(axis=2)
    lit = (a[..., :3].max(axis=2) > 140) & ((a[..., :3].max(axis=2) - a[..., :3].min(axis=2)) > 80)
    ys, xs = np.nonzero(lit & (a[..., 3] > 200))
    # bande des segments : rangées où plus de 15 % des pixels sont allumés
    rows = [y for y in range(a.shape[0]) if lit[y].sum() > 0.15 * (xs.max() - xs.min())]
    y0, y1 = min(rows), max(rows)
    cols = np.nonzero(lit[y0:y1 + 1].any(axis=0))[0]
    # écran : zone sombre qui entoure la bande
    dark = ((lum < 40) & (a[..., 3] > 200)).astype(np.uint8)
    n, lab, st, _ = cv2.connectedComponentsWithStats(dark)
    k = 1 + int(np.argmax(st[1:, cv2.CC_STAT_AREA])); x, y, w, h = st[k, :4]
    return im, {"screen": [int(x), int(y), int(x + w), int(y + h)], "band": [int(cols.min()), int(y0), int(cols.max()), int(y1)]}

def clean_needle(im):
    """Efface l'aiguille de démonstration du vumètre analogique (retouche), renvoie le pivot et le rayon."""
    import cv2
    a = np.array(im); rgb = a[..., :3].astype(np.int32); lumi = rgb.mean(axis=2)
    H, W = lumi.shape; bb = im.getbbox(); cx = (bb[0] + bb[2]) // 2
    # pivot : capuchon gris au bas du cadran ; aiguille : pixels sombres et peu saturés au-dessus
    region = (slice(bb[1] + 40, bb[3] - 60), slice(bb[0] + 60, bb[2] - 60))
    sat = rgb.max(axis=2) - rgb.min(axis=2)
    needle = (lumi < 120) & (sat < 60)
    m = np.zeros((H, W), np.uint8); m[region] = needle[region].astype(np.uint8) * 255
    arcmask = m.copy()
    # ne garder que la composante allongée la plus grande (l'aiguille), pas les graduations
    n, lab, st, _ = cv2.connectedComponentsWithStats(m)
    k = 1 + int(np.argmax(st[1:, cv2.CC_STAT_HEIGHT])); mask = (lab == k).astype(np.uint8) * 255
    ys, xs = np.nonzero(mask); top = int(ys.argmin()); pivot = [int(xs[ys.argmax()]), int(ys.max())]
    # arc de l'échelle (pour le redessiner par-dessus la retouche) : cercle ajusté sur les pixels sombres hors aiguille
    others = (arcmask > 0) & (lab != k); oy, ox = np.nonzero(others)
    A_ = np.c_[2 * ox, 2 * oy, np.ones_like(ox)]; sol = np.linalg.lstsq (A_, ox ** 2 + oy ** 2, rcond=None)[0]
    ccx, ccy = sol[0], sol[1]; rad = float(np.sqrt(sol[2] + ccx ** 2 + ccy ** 2))
    mask = cv2.dilate(mask, np.ones((5, 5), np.uint8), iterations=2)
    bgr = cv2.cvtColor(a[..., :3], cv2.COLOR_RGB2BGR); fix = cv2.inpaint(bgr, mask, 6, cv2.INPAINT_TELEA)
    a[..., :3] = cv2.cvtColor(fix, cv2.COLOR_BGR2RGB)
    return Image.fromarray(a, "RGBA"), {"pivot": pivot, "tip": [int(xs[top]), int(ys[top])], "arc": [float(ccx), float(ccy), rad],
                                        "arcX": [int(ox.min()), int(ox.max())]}

meta = {}
for lid, prod, lay, ctl, acc in LAYOUTS:
    L = PACK / "Layouts" / lay; C = PACK / prod / "Controls" / ctl
    bg = Image.new("RGBA", (1220, 1290), (0, 0, 0, 0))
    for f in ["00_Backplate_Base.png", "01_Frame_Highlight_Overlay.png", "02_Accent_And_Screw_Overlay.png"]: bg.alpha_composite(q(L / f))
    if ctl == "Angular_Orange" and (C / "Angular_Corner_Detail").exists(): bg.alpha_composite(q(C / "Angular_Corner_Detail/Composite.png"))
    mbase = q(C / "Gain_Reduction_Meter/Base.png")
    if ctl == "Beige_Analog": mbase, mdraw = clean_needle(mbase)
    else: mbase, mdraw = clean_segments(mbase)
    bg.alpha_composite(q(C / "Gain_Reduction_Meter/Shadow.png")); bg.alpha_composite(mbase); bg.alpha_composite(q(C / "Layout_Button/Composite.png"))
    key = "L7" if prod == "L7" else "L701_" + ctl
    cap, top, bot = CAP[key]
    faders = {}
    if prod == "L7":
        fc = q(C / "Fader_Track_And_Cap/Composite.png")
        for nm, dx in (("in", 0), ("out", 365)):
            t = Image.new("RGBA", fc.size, (0, 0, 0, 0)); t.alpha_composite(fc, (dx, 0)) if dx else t.alpha_composite(fc)
            t = erase_cap(t, cap, top, bot, dx); bg.alpha_composite(t)
            faders[nm] = {"cx": (cap[0] + cap[2]) / 2 + dx, "top": top, "bottom": bot, "capW": cap[2] - cap[0], "capH": cap[3] - cap[1]}
        save(fc, f"{lid}_cap.webp", cap)
    else:
        for nm, f, dx in (("in", "Input_Fader_Track_And_Cap", 0), ("out", "Output_Fader_Track_And_Cap", 365)):
            fc = q(C / f / "Composite.png")
            if nm == "in": save(fc, f"{lid}_cap.webp", cap)
            bg.alpha_composite(erase_cap(fc, cap, top, bot, dx))
            faders[nm] = {"cx": (cap[0] + cap[2]) / 2 + dx, "top": top, "bottom": bot, "capW": cap[2] - cap[0], "capH": cap[3] - cap[1]}
    save(bg, f"{lid}_bg.webp")
    parts = {}
    def part(name, path):
        im = q(path); bb = im.getbbox(); save(im, f"{lid}_{name}.webp", bb); parts[name] = list(bb)
    part("knob_rel", C / "Release_Knob/Composite.png")
    part("link_on", C / "Link_Button/Composite.png"); part("link_off", C / "Link_Button_OFF/Composite.png")
    if prod == "L701":
        part("knob_loud", C / "Loudness_Target_Knob/Composite.png"); part("loud_on", C / "Loudness_Enable_Button/Composite.png")
        for m in ["ANALOG", "OPTICAL", "ELECTRO", "DIGITAL"]:
            part(f"mode_{m}_on", C / f"Response_Modes/Response_{m}_ON/Composite.png"); part(f"mode_{m}_off", C / f"Response_Modes/Response_{m}_OFF/Composite.png")
    meter = list(q(C / "Gain_Reduction_Meter/Base.png").getbbox())
    meta[lid] = {"product": prod, "accent": acc, "faders": faders, "parts": parts, "meter": meter, "draw": mdraw,
                 "layoutBtn": list(q(C / "Layout_Button/Base.png").getbbox()), "needle": ctl == "Beige_Analog"}
(OUT / "layouts.json").write_text(json.dumps(meta, indent=1))
print("ok", len(list(OUT.glob("*.webp"))), "images")
