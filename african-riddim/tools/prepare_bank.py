#!/usr/bin/env python3
"""Banques de samples d'African Riddim (format .afrb lu par le moteur).
Usage : python3 tools/prepare_bank.py <dossier VCSL> <dossier du ZIP DonMoja> <sortie>
Écrit :
  bank/cc0.afrb                     banque CC0 (Versilian Community Sample Library) intégrée au plugin
  <sortie>/AfricanRiddim_Test.afrb  banque de test (samples du ZIP), installée à part, hors dépôt public
  <sortie>/bank_report.json         inventaire (zones, notes racines, sources, licences)
Traitement : mono, 32 kHz, 16 bits ; silence de début coupé ; durée plafonnée (fondu) ; crête à -1 dBFS
(les couches de vélocité d'un même son gardent leur écart d'origine) ; note racine lue dans le nom puis vérifiée
par mesure (autocorrélation) ; les sons sans hauteur nette deviennent des kits (un son par touche à partir de C3)."""
import json, math, pathlib, re, struct, sys, glob
import numpy as np, soundfile as sf
from scipy.signal import resample_poly
VCSL, ZIP, OUT = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2]), pathlib.Path(sys.argv[3])
ROOT = pathlib.Path(__file__).resolve().parent.parent
SR = 32000
NOTE = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}

def load(p):
    try: x, rate = sf.read(str(p), always_2d=True)
    except Exception:
        import subprocess, io
        raw = subprocess.run(["ffmpeg", "-v", "quiet", "-i", str(p), "-f", "wav", "-"], capture_output=True).stdout
        try: x, rate = sf.read(io.BytesIO(raw), always_2d=True)
        except Exception: print("   illisible :", pathlib.Path(p).name); return None
    x = x.mean(axis=1).astype(np.float64)
    g = math.gcd(int(rate), SR); x = resample_poly(x, SR // g, int(rate) // g)
    return x

def trim(x, maxs, fade=0.03):
    a = np.abs(x); pk = a.max() + 1e-12
    i0 = int(np.argmax(a > pk * 10 ** (-45 / 20))); i0 = max(0, i0 - int(0.002 * SR))
    x = x[i0:]
    # fin : dernier point au-dessus de -60 dB
    nz = np.nonzero(np.abs(x) > pk * 1e-3)[0]; end = (nz[-1] + int(0.05 * SR)) if len(nz) else len(x)
    x = x[:min(len(x), end, int(maxs * SR))].copy()
    nf = min(len(x) // 4, int(fade * SR)); 
    if nf > 0: x[-nf:] *= np.linspace(1, 0, nf) ** 2
    return x

def name_midi(s):
    m = re.search(r"(?<![A-Za-z])([A-G])(#|b)?(-?\d)(?!\d)", s)
    if not m: return None
    n = NOTE[m.group(1)] + (1 if m.group(2) == "#" else -1 if m.group(2) == "b" else 0)
    return n + 12 * (int(m.group(3)) + 1)

def detect(x, hint=None):
    """fréquence fondamentale (Hz) et confiance, sur la partie tenue"""
    seg = x[int(0.03 * SR): int(0.03 * SR) + int(0.25 * SR)]
    if len(seg) < 2048: seg = x[:4096]
    seg = (seg - seg.mean()) * np.hanning(len(seg)); n = len(seg)
    F = np.fft.rfft(seg, 2 * n); ac = np.fft.irfft(F * np.conj(F))[:n]; ac /= ac[0] + 1e-12
    if hint: fmin, fmax = hint / 1.5, hint * 1.5
    else: fmin, fmax = 40, 2200
    lo, hi = max(2, int(SR / fmax)), min(n - 2, int(SR / fmin))
    if hi <= lo: return 0, 0
    L = lo + int(np.argmax(ac[lo:hi]))
    if not hint:
        for d in (2, 3, 4):
            l2 = round(L / d)
            if l2 >= lo and ac[l2] > .9 * ac[L]: L = l2
    y0, y1, y2 = ac[L - 1], ac[L], ac[L + 1]; d = 0.5 * (y0 - y2) / (y0 - 2 * y1 + y2 + 1e-12)
    return SR / (L + d), float(ac[L])

def midi_of(hz): return 69 + 12 * math.log2(hz / 440)

# ------------------------------------------------------------------ définition des instruments
def V(*parts): return sorted(glob.glob(str(VCSL.joinpath(*parts))))
def Z(*parts): return sorted(glob.glob(str(ZIP.joinpath(*parts))))
B = ("ONE SHOTS AFRO PERCU",)
CC0 = "CC0 1.0 — Versilian Community Sample Library (VCSL), Versilian Studios / Sam Gossner, https://github.com/sgossner/VCSL"
TST = "Samples fournis par DonMoja (ZIP de test) — droits de redistribution à confirmer"
SPK = "soundpacks.com (packs gratuits) — redistribution dans un plugin à confirmer"
INSTR = [
 # clé, banque, mode, fichiers, durée max, licence
 ("kal_ke", "cc0", "mel", V("Idiophones/Plucked Idiophones/Kalimba, Kenya/*.wav"), 1.8, CC0),
 ("kal_tz", "cc0", "mel", V("Idiophones/Plucked Idiophones/Kalimba, Tanzania/*.wav"), 1.8, CC0),
 ("mbira_s", "cc0", "mel", V("Idiophones/Plucked Idiophones/Mbira dzaVadzimu Nyamaropa, Zimbabwe, Low B/*.wav"), 1.8, CC0),
 ("nyunga", "cc0", "mel", V("Idiophones/Plucked Idiophones/Nyunga Nyunga, Mozambique, Low F/*.wav"), 1.8, CC0),
 ("balafon_s", "cc0", "mel", V("Idiophones/Struck Idiophones/Balafon/Hard Mallet/*.wav"), 2.0, CC0),
 ("agogo_s", "cc0", "kit", V("Idiophones/Struck Idiophones/Agogo Bells/*.wav"), 1.5, CC0),
 ("slit", "cc0", "kit", V("Idiophones/Struck Idiophones/Slit Drum/*.wav"), 1.5, CC0),
 ("darbuka_s", "cc0", "kit", V("Membranophones/Struck Membranophones/Darbuka/*.wav"), 1.2, CC0),
 ("bendir_s", "cc0", "kit", V("Membranophones/Struck Membranophones/Frame Drum/*.wav"), 1.8, CC0),
 ("conga_s", "cc0", "kit", V("Membranophones/Struck Membranophones/Conga/*.wav") + [f for f in V("Membranophones/Struck Membranophones/Bongos/*.wav") if "Roll" not in f], 1.2, CC0),
 ("sax_s", "cc0", "mel", V("Aerophones/Reed Aerophones/Tenor Saxophone/Non-Vibrato/*.wav"), 2.2, CC0),
 ("marimba_s", "cc0", "mel", V("Idiophones/Struck Idiophones/Marimba/*.wav"), 1.8, CC0),
 ("shaker_s", "cc0", "kit", [f for f in V("Idiophones/Struck Idiophones/Shaker, Small/*.wav") if "Roll" not in f] + V("Idiophones/Struck Idiophones/Cabasa/*.wav"), 1.0, CC0),
 # banque de test (ZIP)
 ("xylo_t", "test", "mel", Z("xylophone_samples_pack/*/*.wav") + Z(*B, "Xylophone/*.wav"), 1.6, SPK),
 ("gtr_ac_t", "test", "mel", [f for f in Z("acoustic_guitar_sound_pack/*.wav") if re.fullmatch(r"[A-G]#?\d", pathlib.Path(f).stem)], 3.5, SPK),
 ("uke_t", "test", "kit", Z("ukulele_sample_pack/*.wav"), 1.5, SPK),
 ("djembe_t", "test", "kit", Z(*B, "Djembe/*.wav"), 1.3, TST),
 ("udu_t", "test", "kit", Z(*B, "Udu/*.wav"), 1.0, TST),
 ("dundun_t", "test", "kit", Z(*B, "Dundun/*.wav") + Z(*B, "Bougarabou/*.wav"), 2.0, TST),
 ("sabar_t", "test", "kit", Z(*B, "Sabar/*.wav"), 2.0, TST),
 ("conga_t", "test", "kit", Z(*B, "Conga/*.*") + Z(*B, "Bongo/*.wav") + Z(*B, "Cajon/*.wav") + Z(*B, "Tam-Tam/*.wav"), 1.5, TST),
 ("cloches_t", "test", "kit", Z(*B, "Gankogui Agogo/*.wav") + Z(*B, "Cowbell/*.wav"), 1.0, TST),
 ("shaker_t", "test", "kit", Z(*B, "Shaker/*.wav") + Z(*B, "Maracas/*.wav") + Z(*B, "Cabasa/*.wav"), 1.5, TST),
 ("logdrum_t", "test", "mel", [f for f in Z(*B, "Log Drum/*.wav") if "onmoja" in f.lower()], 1.2, "Log drums créés par DonMoja — droits détenus par l'auteur"),
 ("logdrum2_t", "test", "mel", [f for f in Z(*B, "Log Drum/*.wav") + Z(*B, "Shekere/*.wav") if "SLIZ" in f], 1.2, TST),
 ("marimba_t", "test", "mel", Z(*B, "Marimba/*.wav"), 1.2, TST),
 ("kalimba_t", "test", "mel", [f for f in Z(*B, "Kalimba/*.wav")], 3.0, TST),
 ("sax_t", "test", "mel", [f for f in Z(*B, "Sax/*.wav") if "130mj" in f or "(11)" in f], 3.0, TST),
 ("trumpet_t", "test", "mel", [f for f in Z(*B, "Trompette/*.wav")], 2.8, TST),
 ("flute_t", "test", "mel", [f for f in Z(*B, "Flute/*.wav") if "D#4" in f or "Flutey" in f], 2.0, TST),
 ("epiano_t", "test", "mel", [f for f in Z(*B, "Piano/*.wav") if "grand" in f or "keys_33" in f], 3.0, TST),
 ("maghreb_t", "test", "kit", [f for f in Z(*B, "Darbuka/*.wav") if "Hit" in f or "Finger" in f] + Z(*B, "Bendir Frame Drum/*.wav") + Z(*B, "Tambourine/*.wav"), 2.0, TST),
 ("tabla_t", "test", "kit", Z(*B, "Tabla/*.wav"), 1.0, TST),
 ("b808_t", "test", "mel", [f for f in Z(*B, "Basse/*.wav") if "808" in f], 2.5, TST),
 ("synth_t", "test", "mel", [f for f in Z(*B, "Synth/*.wav") if "Mushroom_C" in f or "How_Bout" in f], 2.0, TST),
 ("steel_t", "test", "mel", Z(*B, "Steel Drum/*.wav"), 1.8, TST),
 ("percu_t", "test", "kit", Z(*B, "Clave/*.wav") + Z(*B, "Woodblock/*.wav") + Z(*B, "Guiro/*.wav") + Z(*B, "Triangle/*.wav") + Z(*B, "Timbales/*.wav") + Z(*B, "Cuica/*.wav") + Z(*B, "Pandeiro/*.wav") + Z(*B, "Surdo/*.wav") + Z(*B, "Rainstick/*.wav"), 1.5, TST),
 ("keys_t", "test", "kit", [f for f in Z("Melodic Keys Sample Pack/*.wav") if pathlib.Path(f).stem in ("chill-rhodes-broken-Cm7", "chill-piano-90-BbmEb7", "chill-piano-90-Gm7C7alt", "epiano-two-chords", "jazzy-minor-piano-chords", "christmas_rhodes", "cheapdirtypiano", "soft-hipass-echopiano", "organ-crescendo", "almost-the-doors-organ", "chill_epiano_7ths_with_cric", "cole_porter_bamboo_tree")], 6.0, SPK),
]
# notes connues des samples sans nom de note exploitable
FORCE = {"Wild_Mushroom_C": 60, "Sax130mj01-Bb": None}
SPECTRAL = ("logdrum", "Log disto", "log Key", "grand f b1", "keys_33")   # sons quasi sinusoïdaux : pic du spectre sur la partie tenue

def group_key(f):
    s = pathlib.Path(f).stem
    s = re.sub(r"_(vl?|v)\d", "", s); s = re.sub(r"_rr\d", "", s); s = re.sub(r"_(loud|med|soft)_\d+", "", s)
    return s

def vel_of(f):
    s = pathlib.Path(f).stem; m = re.search(r"_(?:vl|v)(\d)", s)
    return int(m.group(1)) if m else 0

def build_inst(key, mode, files, maxs):
    zones, srcs = [], []
    if mode == "kit":
        # une seule prise par son et par couche de vélocité (la première « rr ») : banque plus légère
        seen = {}
        for f in files:
            k = (group_key(f), vel_of(f))
            if k not in seen: seen[k] = f
        files = list(seen.values())
        # deux couches de vélocité au plus (la plus douce et la plus forte)
        byg = {}
        for f in files: byg.setdefault(group_key(f), []).append(f)
        files = []
        for g, fl in byg.items():
            fl = sorted(fl, key=vel_of); files += [fl[0]] + ([fl[-1]] if len(fl) > 1 else [])
        groups = {}
        for f in files:
            if load(f) is None: continue
            groups.setdefault(group_key(f), []).append(f)
        k0 = 48
        for gi, (g, fl) in enumerate(groups.items()):
            vs = sorted(set(vel_of(f) for f in fl)); nv = len(vs)
            ref = None; xs = []
            for f in fl:
                x = trim(load(f), maxs); xs.append((f, x)); pk = np.abs(x).max()
                ref = pk if ref is None else max(ref, pk)
            for f, x in xs:
                vi = vs.index(vel_of(f)); lo_v = int(round(vi * 128 / nv)); hi_v = int(round((vi + 1) * 128 / nv)) - 1
                y = x / (ref + 1e-12) * 10 ** (-1 / 20)
                zones.append(dict(x=y, root=k0 + gi, lo=k0 + gi, hi=k0 + gi, vlo=lo_v, vhi=hi_v, pitched=0)); srcs.append(f)
        n = len(groups)
        # le kit se répète sur tout le clavier (un son par touche, à partir de C3)
        base = list(zones); zones = []
        for z in base:
            for rep in range(-4, 5):
                k = z["lo"] + rep * n
                if 24 <= k <= 108: zones.append(dict(z, lo=k, hi=k, root=k))
        return zones, srcs, n
    # mélodique : note racine
    cand = []
    for f in files:
        x0 = load(f)
        if x0 is None: continue
        x = trim(x0, maxs); stem = pathlib.Path(f).stem
        if any(k in stem for k in SPECTRAL):
            seg = x[int(.15 * SR): int(.40 * SR)]
            if len(seg) < 2000: seg = x[:int(.25 * SR)]
            Fq = np.abs(np.fft.rfft(seg * np.hanning(len(seg)), 1 << 18)); fr = np.fft.rfftfreq(1 << 18, 1 / SR); k = (fr > 30) & (fr < 2000)
            cand.append(dict(f=f, x=x, root=midi_of(float(fr[k][np.argmax(Fq[k])])), conf=1.0, vel=vel_of(f))); continue
        hint = None; weak = False
        for k, v in FORCE.items():
            if k in stem and v: hint = v; weak = True
        if hint is None: hint = name_midi(stem)
        hz, conf = detect(x, 440 * 2 ** ((hint - 69) / 12) if hint else None)
        m = midi_of(hz) if hz > 0 else None
        if hint is not None:
            # le nom donne la note ; la mesure corrige l'octave (conventions C3/C4) et l'accord fin
            if m is not None:
                oct_fix = round((m - hint) / 12) * 12
                root = hint + oct_fix + (m - round(m)) if abs(m - (hint + oct_fix)) < .6 else hint + oct_fix
            else: root = hint
            # re-mesure autour de la note corrigée pour l'accord fin
            hz2, c2 = detect(x, 440 * 2 ** ((round(root) - 69) / 12))
            if hz2 > 0 and abs(midi_of(hz2) - round(root)) < .5: root = midi_of(hz2)
            if weak:
                # étiquette du producteur : on se fie à la mesure sur la partie tenue (après le glissé d'attaque)
                seg = x[int(.12 * SR):]
                if len(seg) > 4000:
                    hz3, c3 = detect(seg, None)
                    if hz3 > 0 and c3 > .8: root = midi_of(hz3)
        else:
            if (m is None or conf < .5) and key == "b808_t":
                w = x[:int(.5 * SR)] * np.hanning(len(x[:int(.5 * SR)])); Fq = np.abs(np.fft.rfft(w, 1 << 17)); fr = np.fft.rfftfreq(1 << 17, 1 / SR)
                k = (fr > 28) & (fr < 160); m = midi_of(float(fr[k][np.argmax(Fq[k])])); conf = .6
            if m is None or conf < .5: continue
            root = m
        cand.append(dict(f=f, x=x, root=root, conf=conf, vel=vel_of(f)))
    # une prise par demi-ton et par couche (la plus nette)
    best = {}
    for c in cand:
        k = (int(round(c["root"])), c["vel"])
        if k not in best or c["conf"] > best[k]["conf"]: best[k] = c
    cs = list(best.values())
    roots = sorted(set(int(round(c["root"])) for c in cs))
    if len(roots) > 16:   # 16 notes racines au plus, réparties sur la tessiture
        keep = set(roots[round(i * (len(roots) - 1) / 15)] for i in range(16))
        cs = [c for c in cs if int(round(c["root"])) in keep]; roots = sorted(keep)
    vs = sorted(set(c["vel"] for c in cs)); nv = len(vs)
    for c in cs:
        r = int(round(c["root"])); i = roots.index(r)
        lo = 21 if i == 0 else (roots[i - 1] + r) // 2 + 1
        hi = 108 if i == len(roots) - 1 else (r + roots[i + 1]) // 2
        lo = max(lo, r - 24); hi = min(hi, r + 24)
        vi = vs.index(c["vel"]); lo_v = int(round(vi * 128 / nv)); hi_v = int(round((vi + 1) * 128 / nv)) - 1
        y = c["x"] / (np.abs(c["x"]).max() + 1e-12) * 10 ** (-1 / 20)
        zones.append(dict(x=y, root=float(c["root"]), lo=lo, hi=hi, vlo=lo_v, vhi=hi_v, pitched=1)); srcs.append(c["f"])
    return zones, srcs, len(roots)

def write_bank(path, insts):
    data = []; pos = 0; hdr = b""
    pool = {}
    for key, zones in insts:
        hdr += struct.pack("<32sI", key.encode()[:31], len(zones))
        for z in zones:
            ident = id(z["x"])
            if ident not in pool:
                a = np.clip(np.round(z["x"] * 32767), -32768, 32767).astype("<i2"); pool[ident] = (pos, len(a)); data.append(a); pos += len(a)
            st, ln = pool[ident]
            hdr += struct.pack("<IIfBBBBI", st, ln, float(z["root"]), z["lo"], z["hi"], z["vlo"], z["vhi"], z["pitched"])
    blob = b"AFRB" + struct.pack("<III", 1, SR, len(insts)) + hdr + struct.pack("<I", pos) + b"".join(a.tobytes() for a in data)
    path.write_bytes(blob); return len(blob)

rep = {}; banks = {"cc0": [], "test": []}
for key, bank, mode, files, maxs, lic in INSTR:
    if not files: print("!! aucun fichier pour", key); continue
    zones, srcs, n = build_inst(key, mode, files, maxs)
    banks[bank].append((key, zones))
    roots = sorted(set(round(z["root"]) for z in zones if z["pitched"]))
    rep[key] = dict(bank=bank, mode=mode, licence=lic, sons=n, zones=len(zones), racines=roots[:40],
                    fichiers=sorted(set(pathlib.Path(s).name for s in srcs)),
                    secondes=round(sum(len(z["x"]) for z in {id(z["x"]): z for z in zones}.values()) / SR, 1))
    print(f"{key:10s} {bank:4s} {mode:3s} sons={n:3d} zones={len(zones):3d} {rep[key]['secondes']:6.1f}s racines={roots[:12]}")
OUT.mkdir(parents=True, exist_ok=True)
print("cc0 :", round(write_bank(ROOT / "bank" / "cc0.afrb", banks["cc0"]) / 1e6, 2), "Mo")
print("test :", round(write_bank(OUT / "AfricanRiddim_Test.afrb", banks["test"]) / 1e6, 2), "Mo")
(OUT / "bank_report.json").write_text(json.dumps(rep, ensure_ascii=False, indent=1), encoding="utf-8")
