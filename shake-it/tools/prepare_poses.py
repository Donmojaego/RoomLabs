#!/usr/bin/env python3
"""Nouvelles danseuses de Shake It (pack « Calques et Poses », 01/12/2026).
Usage : python3 tools/prepare_poses.py <dossier Shake_It_Calques_et_Poses> ui/assets
Pour chaque modèle : les 3 poses (00_Complet, 1536 × 1536) recalées sur les pieds (même ligne de sol, même centre
des pieds), recadrées ensemble puis mises à 600 px de haut -> dancer_<id>.webp (3 images côte à côte) + .json."""
import json, pathlib, sys
import numpy as np
from PIL import Image
SRC, OUT = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
MODELS = {"platine": "01_Blonde", "ambre": "02_Danseuse_noire", "sienna": "04_Sienna", "nova": "05_Nova"}
H = 600
for mid, folder in MODELS.items():
    poses = [Image.open(SRC / folder / f"Pose_0{k}" / "00_Complet.png").convert("RGBA") for k in (1, 2, 3)]
    info = []
    for im in poses:
        a = np.array(im)[..., 3] > 20; ys, xs = np.nonzero(a); y1 = ys.max()
        band = a[y1 - 70: y1 + 1]; fx = np.nonzero(band.any(axis=0))[0]; cx = (fx.min() + fx.max()) / 2   # centre des pieds
        info.append((xs.min(), ys.min(), xs.max() + 1, y1 + 1, cx))
    left = max(i[4] - i[0] for i in info) + 8; right = max(i[2] - i[4] for i in info) + 8; top = max(i[3] - i[1] for i in info) + 8
    half = max(left, right); fw0, fh0 = int(2 * half), int(top + 6)
    s = H / fh0; fw = round(fw0 * s)
    sheet = Image.new("RGBA", (fw * 3, H), (0, 0, 0, 0))
    for k, (im, (x0, y0, x2, y1, cx)) in enumerate(zip(poses, info)):
        fr = Image.new("RGBA", (fw0, fh0), (0, 0, 0, 0))
        fr.alpha_composite(im, (int(round(half - cx)), int(fh0 - 6 - y1)))
        sheet.alpha_composite(fr.resize((fw, H), Image.LANCZOS), (k * fw, 0))
    sheet.save(OUT / f"dancer_{mid}.webp", "WEBP", quality=86, method=6)
    (OUT / f"dancer_{mid}.json").write_text(json.dumps({"frameW": fw, "frameH": H, "frames": 3, "feetY": H - 6 * s}))
    print(mid, "image", fw, "x", H)
