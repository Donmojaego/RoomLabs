#!/usr/bin/env python3
"""Commandes « en relief » de Bruce Lay (pack BRUCE_LAY_Commandes_Relief) → images légères par skin.
Potard : l'index gravé est effacé (l'interface dessine l'index qui tourne ; le boîtier ne tourne pas).
Boutons vierges : le texte est écrit par l'interface. Interrupteur ON / OFF. 8 carreaux d'écho distincts."""
import sys, os, json
import numpy as np, cv2
from PIL import Image
SRC, OUT = sys.argv[1], sys.argv[2]
SK = {"laser": "Laser_Or", "rouge": "KungFu_Rouge", "arcade": "Arcade_Orange"}
def crop(p):
    im = Image.open(p).convert("RGBA"); return im.crop(im.getchannel("A").point(lambda a: 255 if a > 6 else 0).getbbox())
def erase_marker(im):
    a = np.array(im); h, w = a.shape[:2]; cx, cy, R = w / 2, h / 2, min(w, h) / 2
    yy, xx = np.mgrid[0:h, 0:w]; rgb = a[..., :3].astype(int); lum = rgb.mean(axis=2)
    zone = (np.abs(xx - cx) < R * 0.13) & (yy > cy - R * 0.86) & (yy < cy - R * 0.38)
    mask = (zone & ((lum > 150) | (rgb[..., 0] - rgb[..., 2] > 90))).astype(np.uint8) * 255
    mask = cv2.dilate(mask, np.ones((7, 7), np.uint8))
    a[..., :3] = cv2.inpaint(np.ascontiguousarray(a[..., :3]).astype(np.uint8), mask, 7, cv2.INPAINT_TELEA)
    return Image.fromarray(a, "RGBA")
CAP = {"laser": 0.73, "rouge": 0.6, "arcade": 0.64}
meta = {}
for sid, d in SK.items():
    base = f"{SRC}/{d}"
    raw = crop(f"{base}/Potard_Rotatif.png"); capR = CAP.get(sid)
    if capR:   # l'index est gravé sur le bouchon : le bouchon entier tourne (disque séparé), le boîtier reste fixe
        k = raw.copy(); k.thumbnail((260, 260), Image.LANCZOS); k.save(f"{OUT}/bl_{sid}_knob.webp", quality=90)
        c = k.copy(); m = Image.new("L", c.size, 0); from PIL import ImageDraw
        r = c.width / 2 * capR; ImageDraw.Draw(m).ellipse((c.width / 2 - r, c.height / 2 - r, c.width / 2 + r, c.height / 2 + r), fill=255)
        c.putalpha(Image.fromarray(np.minimum(np.array(c.getchannel("A")), np.array(m)))); c.save(f"{OUT}/bl_{sid}_knobcap.webp", quality=90)
    else:
        k = erase_marker(raw); k.thumbnail((260, 260), Image.LANCZOS); k.save(f"{OUT}/bl_{sid}_knob.webp", quality=90)
    b = crop(f"{base}/Bouton_Poussoir.png"); b.thumbnail((320, 320), Image.LANCZOS); b.save(f"{OUT}/bl_{sid}_btn.webp", quality=90)
    face = b.convert("RGB").getpixel((b.width // 2, b.height // 2))
    for s in ("ON", "OFF"):
        t = crop(f"{base}/Interrupteur_{s}.png"); t.thumbnail((200, 200), Image.LANCZOS); t.save(f"{OUT}/bl_{sid}_sw_{s.lower()}.webp", quality=90)
    for i in range(1, 9):
        t = crop(f"{base}/Carreau_Echo_Tap_{i:02d}.png"); t.thumbnail((200, 200), Image.LANCZOS); t.save(f"{OUT}/bl_{sid}_tile{i}.webp", quality=88)
    meta[sid] = {"cap": bool(capR), "btnFace": "#%02x%02x%02x" % face, "btnText": "#3a160e" if sum(face) > 450 else "#f6e7c1"}
print(json.dumps(meta))
