# Burger Tronic — découpe des sprites de l'interface depuis la planche de Ghislain (tools/source/planche_source.png, 1254 px RGBA).
# Résolution native de la planche : pas d'agrandissement artificiel. Sortie : ui/assets/*.webp
import os, numpy as np, cv2
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__)); OUT = os.path.join(HERE, '..', 'ui', 'assets'); os.makedirs(OUT, exist_ok=True)
src = np.array(Image.open(os.path.join(HERE, 'source', 'planche_source.png')).convert('RGBA'))
H, W = src.shape[:2]
hsv = cv2.cvtColor(np.ascontiguousarray(src[..., :3]), cv2.COLOR_RGB2HSV_FULL).astype(int)   # H 0..255
hue, sat, val = hsv[..., 0] * 360 // 256, hsv[..., 1], hsv[..., 2]

def save(name, arr):
    a = arr[..., 3]; ys, xs = np.nonzero(a > 8)
    arr = arr[ys.min():ys.max() + 1, xs.min():xs.max() + 1]
    Image.fromarray(arr).save(os.path.join(OUT, name + '.webp'), 'WEBP', quality=92, method=6)
    print(f'{name:16s} {arr.shape[1]}x{arr.shape[0]}')

def keep_main(arr, minfrac=0.02):
    """supprime les débris (étiquettes voisines) : garde les composantes ≥ minfrac de la plus grande"""
    m = (arr[..., 3] > 30).astype(np.uint8); n, lab, st, _ = cv2.connectedComponentsWithStats(m, 8)
    if n <= 2: return arr
    big = st[1:, 4].max(); keep = np.zeros_like(m, bool)
    for i in range(1, n):
        if st[i, 4] >= big * minfrac: keep |= lab == i
    keep = cv2.dilate(keep.astype(np.uint8), np.ones((3, 3), np.uint8)) > 0
    out = arr.copy(); out[..., 3] = np.where(keep, out[..., 3], 0); return out

def box(x0, y0, x1, y1): return src[y0:y1, x0:x1].copy()

# ---- burger éclaté (colonne droite) : séparation par bandes + couleur dans les zones de recouvrement
X0, X1 = 686, 1112
def classify(y0, y1, cuts):
    """cuts : liste (nom, y_debut, y_fin, test_couleur) — un pixel d'une zone de recouvrement va à la couche dont la couleur correspond"""
    reg = src[y0:y1, X0:X1]; h = hue[y0:y1, X0:X1]; s = sat[y0:y1, X0:X1]; v = val[y0:y1, X0:X1]
    owner = np.full(reg.shape[:2], -1)
    for i, (nm, a, b, test) in enumerate(cuts):
        rows = np.zeros(reg.shape[:2], bool); rows[max(0, a - y0):max(0, b - y0)] = True
        t = test(h, s, v) if test else np.ones_like(rows)
        owner[(owner < 0) & rows & t] = i
    for i, (nm, a, b, test) in enumerate(cuts):   # reste : couche par défaut selon la ligne centrale
        mid = (a + b) // 2
    ys = np.arange(reg.shape[0])[:, None] + y0
    centers = np.array([(a + b) / 2 for (_, a, b, _) in cuts]); bounds = [(a, b) for (_, a, b, _) in cuts]
    for i, (a, b) in enumerate(bounds):
        inside = (ys >= a) & (ys < b)
        owner[(owner < 0) & inside.repeat(reg.shape[1], 1)] = i
    res = {}
    for i, (nm, *_ ) in enumerate(cuts):
        o = reg.copy(); o[..., 3] = np.where(owner == i, o[..., 3], 0); res[nm] = keep_main(o, 0.2 if nm == 'pain_haut' else 0.01)
    return res

green = lambda h, s, v: (h > 55) & (h < 160) & (s > 70)
red = lambda h, s, v: ((h < 18) | (h > 340)) & (s > 120) & (v > 90)
yellow = lambda h, s, v: (h >= 28) & (h <= 58) & (s > 110) & (v > 150)
brown = lambda h, s, v: (v < 115) & (s > 60)
grey = lambda h, s, v: s < 60
bunc = lambda h, s, v: (h >= 15) & (h <= 45) & (s > 80)

top = classify(85, 226, [('pain_haut', 85, 181, bunc), ('rail_haut', 176, 226, grey)])
mid = classify(228, 558, [
    ('panneau_ecran', 228, 344, grey),
    ('salade', 336, 372, green),
    ('tomate', 364, 405, red),
    ('fromage', 396, 434, yellow),
    ('steak', 426, 487, brown),
    ('panneau_fx', 482, 558, grey)])
for d in (top, mid):
    for k, v in d.items(): save(k, v)
save('pain_bas', keep_main(box(686, 558, 1112, 626)))

# ---- logo du plugin (plaque « BURGER TRONIC » fournie dans la planche)
save('logo_plaque', keep_main(box(438, 2, 822, 106)))
# ---- oignon et sauces (rangée du bas), garnitures
save('oignon', keep_main(box(960, 1104, 1088, 1166)))
save('bacon', keep_main(box(1090, 1104, 1248, 1168)))
for nm, (x0, x1) in {'sauce_ketchup': (12, 162), 'sauce_moutarde': (174, 284), 'sauce_mayo': (290, 382), 'sauce_bbq': (389, 523)}.items():
    save(nm, keep_main(box(x0, 1186, x1, 1242)))
save('grille', keep_main(box(472, 1008, 622, 1072)))
save('rail', keep_main(box(892, 992, 1150, 1019)))

# ---- potards : anneau fixe + capuchon tournant (même image, deux masques circulaires)
def knob(name, cx, cy, r, rcap):
    x0, y0 = cx - r, cy - r; k = box(x0, y0, cx + r, cy + r)
    yy, xx = np.mgrid[0:2 * r, 0:2 * r]; d = np.hypot(xx - r + .5, yy - r + .5)
    ring = k.copy(); ring[..., 3] = (ring[..., 3] * np.clip(r - d, 0, 1)).astype(np.uint8)
    cap = k.copy(); cap[..., 3] = (cap[..., 3] * np.clip(rcap - d, 0, 1)).astype(np.uint8)
    for nm, arr in ((name + '_anneau', ring), (name + '_cap', cap)):
        Image.fromarray(arr).save(os.path.join(OUT, nm + '.webp'), 'WEBP', quality=92, method=6)
    print(f'{name:16s} r={r} cap={rcap}')

def center(x0, y0, x1, y1):
    m = src[y0:y1, x0:x1, 3] > 100; ys, xs = np.nonzero(m); return int((xs.min() + xs.max() + 1) / 2) + x0, int((ys.min() + ys.max() + 1) / 2) + y0, int(max(xs.max() - xs.min(), ys.max() - ys.min()) / 2)
for nm, b in {'hero_rouge': (26, 650, 166, 778), 'hero_orange': (166, 650, 298, 778), 'hero_argent': (298, 650, 424, 778), 'hero_ambre': (424, 645, 552, 778),
              'moy_rouge': (588, 673, 668, 753), 'moy_orange': (670, 673, 749, 753), 'moy_bleu': (752, 673, 831, 752), 'moy_vert': (834, 673, 912, 752),
              'pt_argent': (941, 688, 994, 745), 'pt_orange': (1000, 688, 1053, 745), 'pt_bleu': (1059, 688, 1111, 745), 'pt_vert': (1117, 688, 1169, 745), 'pt_ambre': (1175, 688, 1227, 745)}.items():
    cx, cy, r = center(*b); r = min(r, 66)
    knob(nm, cx, cy, r, int(r * (0.60 if nm.startswith('hero') else 0.58)))
