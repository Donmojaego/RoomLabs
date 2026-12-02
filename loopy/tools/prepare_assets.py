#!/usr/bin/env python3
"""Images de l'interface LOOPY.
Usage : python3 tools/prepare_assets.py <DesignPack> <logo or> <logo graphite> <logo turquoise> ui/assets
- fonds Clair / Coloré : recadrés sur le panneau opaque, 1600 px de large (WebP) ;
- logos : recadrés, 900 px de large (WebP)."""
import sys, pathlib
import numpy as np
from PIL import Image
pack, lg, lgr, ltq, out = map(pathlib.Path, sys.argv[1:6])
for theme, name in (("clair", "theme_clair"), ("colore", "theme_ambre")):
    im = Image.open(pack / "assets" / name / "Fond_plugin.png").convert("RGBA")
    a = np.array(im)[..., 3]; ys, xs = np.nonzero(a > 250)
    im = im.crop((xs.min(), ys.min(), xs.max() + 1, ys.max() + 1))
    im = im.resize((1600, round(1600 * im.height / im.width)), Image.LANCZOS)
    im.save(out / f"bg_{theme}.webp", "WEBP", quality=88, method=6); print(theme, im.size)
def cut(p, dst):
    img = Image.open(p).convert("RGBA")   # logos déjà détourés (fond transparent)
    img = img.crop(img.getchannel("A").point(lambda v: 255 if v > 20 else 0).getbbox())
    img = img.resize((900, round(900 * img.height / img.width)), Image.LANCZOS)
    img.save(out / dst, "WEBP", quality=92, method=6); print(dst, img.size)
cut(lg, "logo_or.webp"); cut(lgr, "logo_graphite.webp"); cut(ltq, "logo_turquoise.webp")
