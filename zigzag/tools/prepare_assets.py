#!/usr/bin/env python3
"""Pack ChatGPT (fond vert) + photos du premier pack -> ui/assets/*.webp
python3 tools/prepare_assets.py <dossier pack fond vert> <dossier premier pack ZIGZAG_Assets_3_Skins>"""
import sys, pathlib, numpy as np
from PIL import Image
G, P1 = map(pathlib.Path, sys.argv[1:3]); D = pathlib.Path(__file__).resolve().parent.parent / "ui" / "assets"; D.mkdir(exist_ok=True)
def key(f):
    im = np.asarray(Image.open(f).convert("RGB")).astype(np.float32); r, g, b = im[..., 0], im[..., 1], im[..., 2]
    gx = g - np.maximum(r, b)
    if "Reflet" in f.name or "Vitre" in f.name:   # reflets : blanc, opacité = luminosité
        a = np.clip(((r + b) / 2 - 40) / 200, 0, 1) * 0.85; rgb = np.full(im.shape, 255, np.float32)
    else:
        a = np.clip(1 - (gx - 30) / 90, 0, 1); rgb = np.stack([r, np.minimum(g, np.maximum(r, b) + 8), b], -1)
    return Image.fromarray(np.dstack([rgb, a * 255]).astype(np.uint8), "RGBA")
def save(img, name, w):
    if img.width > w: img = img.resize((w, round(img.height * w / img.width)), Image.LANCZOS)
    img.save(D / f"{name}.webp", "WEBP", quality=90, method=6)
def union(*imgs):
    bb = [i.getbbox() for i in imgs]; return (min(b[0] for b in bb), min(b[1] for b in bb), max(b[2] for b in bb), max(b[3] for b in bb))
def square(*imgs):   # même carré centré pour les pièces qui tournent
    l, t, r, b = union(*imgs); W, H = imgs[0].size; h = max(W / 2 - l, r - W / 2, H / 2 - t, b - H / 2)
    return (round(W / 2 - h), round(H / 2 - h), round(W / 2 + h), round(H / 2 + h))
for k in "ABC":
    f = lambda n: G / f"{k}_{n}.png"
    save(key(f("Panneau_Vide")), f"zz_{k}_panneau", 1536)
    for a, b, n, w in [("Bouton_Off", "Bouton_On", "btn", 320), ("Orbit_Off", "Orbit_On", "orbit", 300)]:
        x, y = key(f(a)), key(f(b)); bb = union(x, y); save(x.crop(bb), f"zz_{k}_{n}_off", w); save(y.crop(bb), f"zz_{k}_{n}_on", w)
    # potard : chaque pièce recadrée sur SON propre centre, même taille de carré -> le bouton tourne sur place dans l'anneau
    s, c = key(f("Potard_Socle")), key(f("Potard_Bouton")); sb, cb = s.getbbox(), c.getbbox()
    h = max(sb[2] - sb[0], sb[3] - sb[1]) / 2 + 4
    for im, b, n in [(s, sb, "ksocle"), (c, cb, "kcap")]:
        cx, cy = (b[0] + b[2]) / 2, (b[1] + b[3]) / 2; save(im.crop((round(cx - h), round(cy - h), round(cx + h), round(cy + h))), f"zz_{k}_{n}", 300)
    for n, w in [("Cadre_Ecran", 1400), ("Plaque", 700), ("Reflet_Vitre", 900)]:
        if f(n).exists(): x = key(f(n)); save(x.crop(x.getbbox()), f"zz_{k}_{n.lower()}", w)
x = key(G / "A_Ornement_Cuir.png"); save(x.crop(x.getbbox()), "zz_A_ornement", 1400)
for n, w in [("Volant", 600), ("Moyeu", 300), ("Carnet", 900), ("Boussole", 160), ("Drapeau", 160), ("Cadre_Valeur", 400), ("Selecteur_Base", 300), ("Selecteur_Manette", 300), ("LED_Off", 120), ("LED_On", 120), ("Interrupteur_Haut", 200), ("Interrupteur_Bas", 200)]:
    x = key(G / f"B_{n}.png"); bb = square(x) if n in ("Volant", "Moyeu", "Selecteur_Manette") else x.getbbox(); save(x.crop(bb), f"zz_B_{n.lower()}", w)
for n, w in [("Hublot_Anneau", 1000), ("Hublot_Vitre", 400)]:
    x = key(G / f"C_{n}.png"); save(x.crop(x.getbbox()), f"zz_C_{n.lower()}", w)
for a, b, n, w in [("Fente_Off", "Fente_On", "fente", 160), ("Barre_Off", "Barre_On", "barre", 400)]:
    x, y = key(G / f"C_{a}.png"), key(G / f"C_{b}.png"); bb = union(x, y); save(x.crop(bb), f"zz_C_{n}_off", w); save(y.crop(bb), f"zz_C_{n}_on", w)
# photos du premier pack
Image.open(P1 / "A_Caravane/A_Desert_Vide.png").convert("RGB").save(D / "zz_A_desert.webp", "WEBP", quality=86)
Image.open(P1 / "A_Caravane/A_Caravane.png").convert("RGBA").save(D / "zz_A_caravane.webp", "WEBP", quality=90)
Image.open(P1 / "B_Rallye/B_Parebrise.png").convert("RGB").save(D / "zz_B_parebrise.webp", "WEBP", quality=86)
Image.open(P1 / "C_Orbite/C_Espace.png").convert("RGB").resize((800, 800)).save(D / "zz_C_espace.webp", "WEBP", quality=84)
Image.open(P1 / "C_Orbite/C_Terre_Carte.png").convert("RGB").save(D / "zz_C_terre.webp", "WEBP", quality=86)
print("ok")
