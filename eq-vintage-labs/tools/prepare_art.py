"""Prépare les façades d'EQ Vintage Labs à partir des maquettes validées (art/src).
- découpe les 9 panneaux (×2),
- remplace la marque « /// » par l'éprouvette Room Labs Audio teintée,
- renomme TG MASTER → ABBEY ROOTS, 550 → 7550 API, 32C → 732C HARRISON,
- efface les aiguilles de VU et les curseurs de fader dessinés (le plugin les dessine en direct).
"""
import os, cv2, numpy as np
from PIL import Image, ImageDraw, ImageFont
H = os.path.dirname(os.path.abspath(__file__)); ART = os.path.join(H, '..', 'art'); SRC = os.path.join(ART, 'src')
FONT = '/usr/share/fonts/truetype/google-fonts/ofl/montserrat/Montserrat[wght].ttf'

def font(px):
    f = ImageFont.truetype(FONT, px)
    try: f.set_variation_by_name('Bold')
    except Exception: pass
    return f

PANELS = {  # nom: (maquette, boîte)
    'a': ('maquette_abc.png', (9, 100, 805, 708)), 'b': ('maquette_abc.png', (817, 100, 1299, 708)), 'c': ('maquette_abc.png', (1308, 100, 2168, 708)),
    'd': ('maquette_british.png', (9, 69, 757, 511)), 'e': ('maquette_british.png', (770, 69, 1536, 511)),
    'f': ('maquette_british.png', (9, 525, 757, 1008)), 'g': ('maquette_british.png', (770, 525, 1536, 1008)),
    'h': ('maquette_american.png', (4, 71, 829, 882)), 'i': ('maquette_american.png', (838, 71, 1703, 882)),
}
MARKS = {'a': (110, 55, 215, 120), 'b': (100, 28, 190, 85), 'c': (262, 50, 358, 115), 'd': (70, 32, 140, 76), 'e': (80, 32, 152, 76),
         'f': (70, 26, 140, 70), 'g': (70, 24, 142, 70), 'h': (85, 36, 168, 90), 'i': (105, 34, 192, 90)}
# Renommages : (boîte à effacer, nouveau texte, taille, couleur)
TEXTS = {
    'g': [((585, 12, 940, 82), 'ABBEY ROOTS', 58, None), ((1268, 28, 1428, 68), 'ABBEY ROOTS', 18, None)],
    'h': [((755, 24, 925, 100), '7550 API', 64, None), ((1432, 42, 1518, 88), '7550', 30, None)],
    'i': [((800, 24, 975, 100), '732C HARRISON', 60, None), ((1484, 42, 1572, 88), '732C', 30, None)],
    'c': [((990, 192, 1120, 262), '7550', 46, None), ((1362, 192, 1482, 262), '732C', 46, None)],
}
NEEDLES = {'d': [((487, 355), (528, 236)), ((955, 355), (994, 236))], 'h': [((1318, 462), (1363, 293))]}
FADER_CAPS = {'f': [(930, 194, 1050, 290), (680, 379, 800, 471), (882, 564, 1002, 656), (603, 748, 723, 840)]}
INPAINT = {'d': [(1280, 340, 1378, 482)]}

logo = np.asarray(Image.open(os.path.join(SRC, 'logo_eprouvette.png')).convert('L'))
alpha = 255 - logo; ys, xs = np.where(alpha > 40); alpha = alpha[ys.min():ys.max() + 1, xs.min():xs.max() + 1]

def erase(img, box, bright=None):
    x0, y0, x1, y1 = box; reg = img[y0:y1, x0:x1]
    g = cv2.cvtColor(reg, cv2.COLOR_RGB2GRAY).astype(int); bg = np.median(g)
    mask = (np.abs(g - bg) > 28).astype(np.uint8) * 255
    mask = cv2.dilate(mask, np.ones((5, 5), np.uint8))
    img[y0:y1, x0:x1] = cv2.inpaint(reg, mask, 6, cv2.INPAINT_TELEA)
    return reg, mask

for n, (src, b) in PANELS.items():
    im = Image.open(os.path.join(SRC, src)).convert('RGB').crop(b)
    im = np.array(im.resize((im.width * 2, im.height * 2), Image.LANCZOS))
    # marque « /// » → éprouvette teintée à la couleur de la marque d'origine
    x0, y0, x1, y1 = MARKS[n]; reg = im[y0:y1, x0:x1].copy()
    g = cv2.cvtColor(reg, cv2.COLOR_RGB2GRAY).astype(int); bg = np.median(g); m = np.abs(g - bg) > 40
    tint = np.median(reg[m], axis=0) if m.any() else np.array([230, 220, 200])
    erase(im, MARKS[n])
    h = int((y1 - y0) * 1.02); w = int(alpha.shape[1] * h / alpha.shape[0])
    a = cv2.resize(alpha, (w, h), interpolation=cv2.INTER_AREA).astype(float) / 255
    cx, cy = (x0 + x1) // 2, (y0 + y1) // 2; px, py = cx - w // 2, cy - h // 2
    sub = im[py:py + h, px:px + w].astype(float)
    im[py:py + h, px:px + w] = (sub * (1 - a[..., None]) + tint[None, None, :] * a[..., None]).astype(np.uint8)
    for box, text, size, col in TEXTS.get(n, []):
        x0, y0, x1, y1 = box; r = im[y0:y1, x0:x1]; gg = cv2.cvtColor(r, cv2.COLOR_RGB2GRAY).astype(int); bgv = np.median(gg)
        mk = np.abs(gg - bgv) > 28; colour = tuple(int(v) for v in np.percentile(r[mk], 70, axis=0)) if mk.any() else (235, 225, 205)
        erase(im, box)
        pil = Image.fromarray(im); d = ImageDraw.Draw(pil); f = font(size)
        tw = d.textlength(text, font=f); d.text(((x0 + x1) / 2 - tw / 2, (y0 + y1) / 2), text, font=f, fill=colour, anchor='lm')
        im = np.array(pil)
    for (p0, p1) in NEEDLES.get(n, []):
        mask = np.zeros(im.shape[:2], np.uint8); cv2.line(mask, p0, p1, 255, 9)
        im = cv2.inpaint(im, mask, 5, cv2.INPAINT_TELEA)
    for (x0, y0, x1, y1) in FADER_CAPS.get(n, []):
        shift = 161 if x0 - 161 >= 470 else -161; y1 += 14
        im[y0:y1, x0:x1] = im[y0:y1, x0 - shift:x1 - shift] if shift > 0 else im[y0:y1, x0 + 161:x1 + 161]
    for (x0, y0, x1, y1) in INPAINT.get(n, []):
        mask = np.zeros(im.shape[:2], np.uint8); mask[y0:y1, x0:x1] = 255
        im = cv2.inpaint(im, mask, 9, cv2.INPAINT_TELEA)
    out = Image.fromarray(im); out = out.resize((out.width * 3 // 4, out.height * 3 // 4), Image.LANCZOS)  # 1,5 × la maquette
    out.save(os.path.join(ART, f'panel_{n}.png'), optimize=True)
    print(n, im.shape[1], im.shape[0], round(im.shape[1] / im.shape[0], 3))
