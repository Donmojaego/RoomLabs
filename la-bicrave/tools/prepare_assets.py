"""Pack « La Bicrave » (Ghislain) → ui/assets : python tools/prepare_assets.py <dossier du pack>
Détourage du fond blanc par remplissage depuis les bords (les blancs intérieurs, ex. comprimés, sont gardés)."""
import sys, pathlib
import numpy as np
from PIL import Image, ImageFilter
from scipy import ndimage

SRC = pathlib.Path(sys.argv[1]); D = pathlib.Path(__file__).resolve().parent.parent / "ui" / "assets"
FAM = [("weed", "01_Weed_Hangar"), ("pills", "02_Pills_Sous_le_pont"), ("crack", "03_Crack_Parking"), ("hash", "04_Hashish_Lowrider"), ("coke", "05_Cocaine_Port")]

def detour(path, size, out, tol=22):
    im = Image.open(path).convert("RGB"); a = np.asarray(im).astype(np.int16)
    white = (255 - a.min(axis=2)) <= tol
    lab, _ = ndimage.label(white)
    border = set(np.unique(np.concatenate([lab[0], lab[-1], lab[:, 0], lab[:, -1]]))) - {0}
    bg = np.isin(lab, list(border))
    alpha = Image.fromarray(np.where(bg, 0, 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(1.2))
    rgba = im.convert("RGBA"); rgba.putalpha(alpha)
    rgba = rgba.crop(rgba.getbbox()); rgba.thumbnail((size, size), Image.LANCZOS)
    rgba.save(D / out, "WEBP", quality=88, method=6); return rgba.size

for k, f in FAM:
    bg = Image.open(SRC / "01_Fonds" / (f + ".png")).convert("RGB")
    # pleine résolution de la source (1400 × 1050), légère accentuation, JPEG haute qualité (plus de flou ni de pixels)
    bg = bg.crop((0, 110, 1400, 1160)).filter(ImageFilter.UnsharpMask(radius=1.2, percent=60, threshold=2))
    bg.save(D / f"bc_bg_{k}.jpg", "JPEG", quality=93, optimize=True, progressive=True, subsampling=0)
    detour(SRC / "06_Commandes_Par_Skin" / f / "01_Grand_Potard.png", 220, f"bc_knob_{k}.webp")
    detour(SRC / "06_Commandes_Par_Skin" / f / "02_Petit_Potard.png", 160, f"bc_knobs_{k}.webp")
    detour(SRC / "06_Commandes_Par_Skin" / f / "03_Bouton_Off.png", 160, f"bc_off_{k}.webp")
    detour(SRC / "06_Commandes_Par_Skin" / f / "04_Bouton_On.png", 160, f"bc_on_{k}.webp")
    for i, n in [(1, "closed"), (2, "full"), (3, "half"), (4, "part")]:
        p = next((SRC / "04_Animation" / f).glob(f"0{i}_*.png"))
        detour(p, 300 if i < 4 else 200, f"bc_bag_{k}_{n}.webp")
detour(SRC / "02_Commandes" / "12_Cadre_Pad_Reverb.png", 260, "bc_pad.webp")
print("ok")
