#!/usr/bin/env python3
"""Prépare les images de Bruce Lay à partir du pack de design (dossier passé en argument).
- fonds des 3 skins + cadre (Frame_Overlay) fusionnés → <skin>_bg.webp (1586 × 992)
- commandes de chaque skin (potards recadrés sur le cadran, boutons, carreau d'écho)
- 20 poses du coup de pied, recadrées sur la même boîte (aucun saut d'une image à l'autre), partagées par les 3 skins
"""
import sys, os, json
from PIL import Image
SRC = sys.argv[1]; OUT = sys.argv[2]; os.makedirs(OUT, exist_ok=True)
import numpy as np, cv2
def erase_needle(im):
    """retire l'aiguille gravée (dessinée ensuite par l'interface, qui la fait tourner sans tourner la graduation)"""
    a = np.array(im); h, w = a.shape[:2]; cx, cy = w / 2, h / 2 * 1.0; R = w / 2
    yy, xx = np.mgrid[0:h, 0:w]; r = np.hypot(xx - cx, yy - cy)
    lum = a[..., :3].astype(int).mean(axis=2)
    mask = (((lum > 140) & (r < R * 0.66)) | ((lum > 120) & (r < R * 0.79) & (xx < cx - R * .3) & (yy < cy - R * .3))).astype(np.uint8) * 255
    mask = cv2.dilate(mask, np.ones((5, 5), np.uint8))
    rgb = cv2.inpaint(np.ascontiguousarray(a[..., :3]), mask, 6, cv2.INPAINT_TELEA)
    a[..., :3] = rgb
    return Image.fromarray(a, "RGBA")
SKINS = {"laser": "Laser", "rouge": "Kung_Fu_Rouge", "arcade": "Arcade_Orange"}
BG = {"laser": "Laser_Background_Transparent.png", "rouge": "Kung_Fu_Rouge_Background_Transparent.png", "arcade": "Arcade_Orange_Background_Transparent.png"}
meta = {"skins": {}}
for sid, folder in SKINS.items():
    bg = Image.open(f"{SRC}/Backgrounds/{BG[sid]}").convert("RGBA")
    ov = Image.open(f"{SRC}/Controls/{folder}/Frame_Overlay.png").convert("RGBA")
    if ov.size == bg.size: bg.alpha_composite(ov)
    bg.save(f"{OUT}/bl_{sid}_bg.webp", quality=86)
    m = {}
    for f in sorted(os.listdir(f"{SRC}/Controls/{folder}")):
        if not f.endswith(".png") or f.startswith("Frame_Overlay"): continue
        im = Image.open(f"{SRC}/Controls/{folder}/{f}").convert("RGBA")
        name = f[:-4].lower()
        if name.startswith("knob_"):
            # cadran seul (sans le libellé gravé) : boîte de l'alpha sur la partie haute
            bb = im.getchannel("A").getbbox(); w = bb[2] - bb[0]
            im = im.crop((bb[0], bb[1], bb[2], bb[1] + w))
            im = erase_needle(im)
        else:
            im = im.crop(im.getchannel("A").getbbox())
        im.save(f"{OUT}/bl_{sid}_{name}.webp", quality=90)
        c = im.convert("RGB").getpixel((int(im.width * 0.13), int(im.height * 0.5)))
        m[name] = {"w": im.width, "h": im.height, "center": "#%02x%02x%02x" % c}
    meta["skins"][sid] = m
frames = [Image.open(f"{SRC}/Animation/Frames/BRUCE_LAY_Kick_{i:02d}.png").convert("RGBA") for i in range(1, 21)]
bb = None
for f in frames:
    b = f.getchannel("A").point(lambda a: 255 if a > 8 else 0).getbbox()
    bb = b if bb is None else (min(bb[0], b[0]), min(bb[1], b[1]), max(bb[2], b[2]), max(bb[3], b[3]))
H = 640
for i, f in enumerate(frames, 1):
    c = f.crop(bb); c = c.resize((round(c.width * H / c.height), H), Image.LANCZOS); c.save(f"{OUT}/bl_kick_{i:02d}.webp", quality=82)
meta["kick"] = {"w": round((bb[2] - bb[0]) * H / (bb[3] - bb[1])), "h": H}
json.dump(meta, open(f"{OUT}/bl_meta.json", "w"), indent=1)
print(json.dumps(meta["kick"]), {k: list(v.keys()) for k, v in meta["skins"].items()}["laser"])
