#!/usr/bin/env python3
"""Remplace l'icône « ondes » du logo Room Labs gravé dans les fonds par l'éprouvette officielle (common/brand),
teintée à la couleur de l'icône d'origine. Le texte ROOM LABS AUDIO reste. (règle commune du 08/12/2026)"""
import numpy as np, cv2, sys
from PIL import Image
ROOT = sys.argv[1] if len(sys.argv) > 1 else "."
mask_src = Image.open(f"{ROOT}/../common/brand/rl_eprouvette_mask.png").convert("RGBA")
ZONES = {"soupe": [(110, 50, 200, 120), (555, 0, 640, 70)], "ramen": [(95, 20, 200, 110)]}
for t, zones in ZONES.items():
    p = f"{ROOT}/ui/assets/plate_{t}.webp"; im = Image.open(p).convert("RGBA"); a = np.array(im)
    for (x0, y0, x1, y1) in zones:
        y0 -= 0; reg = a[y0:y1, x0:x1, :3].astype(int)
        orange = (reg[..., 0] > 180) & (reg[..., 0] - reg[..., 2] > 90) & (reg[..., 1] < 170)
        ys, xs = np.nonzero(orange)
        if len(xs) < 20: print("pas d'icône", t, (x0, y0)); continue
        bx0, by0, bx1, by1 = xs.min() + x0, ys.min() + y0, xs.max() + x0 + 1, ys.max() + y0 + 1
        col = tuple(int(v) for v in np.median(a[y0:y1, x0:x1, :3][orange], axis=0))
        m = np.zeros(a.shape[:2], np.uint8); m[y0:y1, x0:x1][orange] = 255; m = cv2.dilate(m, np.ones((7, 7), np.uint8))
        a[..., :3] = cv2.inpaint(np.ascontiguousarray(a[..., :3]), m, 9, cv2.INPAINT_TELEA)
        h = int((by1 - by0) * 1.15); tube = mask_src.copy(); tube.thumbnail((h, h), Image.LANCZOS)
        tint = Image.new("RGBA", tube.size, col + (255,)); tint.putalpha(tube.getchannel("A"))
        base = Image.fromarray(a, "RGBA"); cx, cy = (bx0 + bx1) // 2, (by0 + by1) // 2
        base.alpha_composite(tint, (cx - tube.width // 2, cy - tube.height // 2)); a = np.array(base)
        print(t, "icône", (bx0, by0, bx1, by1), "couleur", col)
    Image.fromarray(a, "RGBA").convert("RGB").save(p, quality=90)
