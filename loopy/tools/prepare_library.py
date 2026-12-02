#!/usr/bin/env python3
"""Bibliothèque de LOOPY (Room Labs Audio).
Usage : python3 tools/prepare_library.py "<dossier LOOP STEMS>" <sortie Library> <rapport.md>

Noms d'entrée : « G01 - 96BPM - C - 1 Drum - xxx.mp3 » (tonalité facultative ; rôles 1 Drum, 2 Drum Accomp, 3 Bass, 4 Perc-Hat, 5 Instru).
Pour chaque fichier :
- décodage (ffmpeg), 44,1 kHz stéréo ;
- longueur ramenée au nombre exact de mesures (1, 2, 4, 8 ou 16) au tempo annoncé ;
- contrôles : longueur réelle vs mesures, saut au point de bouclage (clic), crête, niveau RMS, silence au début ;
- tonalité estimée (chroma + profils de Krumhansl) pour Bass / Instru, comparée à la tonalité annoncée ;
- export Ogg Vorbis (q5) : Library/loops/G01_DRUMS.ogg … + Library/library.json (métadonnées, forme d'onde 96 points)."""
import json, math, pathlib, re, subprocess, sys
import numpy as np, soundfile as sf

SRC, OUT, REPORT = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2]), pathlib.Path(sys.argv[3])
SR = 44100
ROLES = {"1": "drums", "2": "top", "3": "bass", "4": "perc", "5": "instru"}
ROLE_FR = {"drums": "DRUMS", "top": "TOP", "bass": "BASS", "perc": "PERC", "instru": "INSTRU"}
NOTES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]
FLAT = {"Db": "C#", "Eb": "D#", "Gb": "F#", "Ab": "G#", "Bb": "A#"}
STYLE_WORDS = [("Amapiano", ["amapiano", "log drum"]), ("Afrobeat", ["afro", "ghana", "fuji", "kamanu", "patcheko", "beni", "egbam", "o.y productions", "naija", "shege", "iskaba", "eazi", "wizkid", "burna"]),
               ("Dancehall", ["dancehall", "caribbean", "reggae", "tropical"]), ("Latin", ["latin", "bongo", "conga", "reggaeton"]),
               ("Trap", ["trap", "southside", "808", "future", "subkick"]), ("Hip-Hop", ["hip hop", "hiphop", "boom", "retro"]), ("Arabe", ["arab"])]
# profils de Krumhansl-Kessler
MAJ = np.array([6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88]); MIN = np.array([6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17])

def parse_key(k):
    if not k: return None, None
    m = re.match(r"([A-G])([#b]?)(m?)$", k)
    root = m.group(1) + m.group(2); root = FLAT.get(root, root)
    return NOTES.index(root), "minor" if m.group(3) else "major"

def decode(p):
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", str(p), "-f", "f32le", "-ac", "2", "-ar", str(SR), "-"], capture_output=True, check=True).stdout
    return np.frombuffer(raw, dtype="<f4").reshape(-1, 2).copy()

def estimate_key(x):
    m = x.mean(axis=1); n = 8192; hop = 4096; chroma = np.zeros(12)
    win = np.hanning(n); freqs = np.fft.rfftfreq(n, 1 / SR); ok = (freqs > 40) & (freqs < 2000)
    pcs = (np.round(12 * np.log2(freqs[ok] / 440.0)) + 9) % 12
    for i in range(0, max(1, len(m) - n), hop):
        F = np.abs(np.fft.rfft(m[i:i + n] * win))[ok]
        np.add.at(chroma, pcs.astype(int), F)
    if chroma.sum() <= 0: return None, None, 0
    best = (-2, 0, "major")
    for r in range(12):
        for prof, sc in ((MAJ, "major"), (MIN, "minor")):
            c = np.corrcoef(np.roll(prof, r), chroma)[0, 1]
            if c > best[0]: best = (c, r, sc)
    return best[1], best[2], best[0]

def key_from_name(orig):
    # tonalité écrite dans le nom d'origine (« _F#_ », « 96_c#_ », « Gmin », « Dm7 », « C# Major »…)
    toks = re.split(r"[\s_\-()\[\]]+", orig)
    found = None
    for t in toks:
        m = re.match(r"^([A-Ga-g])([#b]?)(m|min|minor|maj|major|m7|7)?$", t)
        if not m: continue
        if not m.group(2) and not m.group(3) and not m.group(1).isupper(): continue   # « a », « e » seuls : trop ambigus
        if not m.group(2) and not m.group(3) and len(toks) > 2 and t in ("A",): continue
        root = m.group(1).upper() + m.group(2); root = FLAT.get(root, root)
        if root not in NOTES: continue
        sc = "minor" if (m.group(3) or "").startswith("m") and not (m.group(3) or "").startswith("maj") else "major"
        found = (NOTES.index(root), sc)
    return found

def keyname(r, sc): return "—" if r is None else NOTES[r] + ("m" if sc == "minor" else "")

files = sorted(p for p in SRC.iterdir() if p.suffix.lower() in (".mp3", ".wav", ".ogg", ".flac", ".aif", ".aiff"))
pat = re.compile(r"^(G\d+) - (\d+)BPM - (?:([A-G][#b]?m?) - )?([1-5]) (?:Drum Accomp|Drum|Bass|Perc-Hat|Instru) - (.+)\.\w+$")
(OUT / "loops").mkdir(parents=True, exist_ok=True)
fams, loops, issues = {}, [], []
for p in files:
    m = pat.match(p.name)
    if not m: issues.append((p.name, "nom non reconnu — ignoré")); continue
    fid, bpm, key, rn, orig = m.group(1), int(m.group(2)), m.group(3), m.group(4), m.group(5)
    role = ROLES[rn]
    x = decode(p)
    dur = len(x) / SR; beats = dur * bpm / 60
    bars_f = beats / 4
    bars = min((1, 2, 4, 8, 16), key=lambda b: abs(math.log(b / max(bars_f, 1e-3))))
    dev = (bars_f - bars) / bars * 100
    note = []
    if abs(dev) > 3: note.append(f"longueur {dur:.2f} s = {bars_f:.2f} mesures à {bpm} BPM (≠ {bars}) : recadrée")
    # silence au début
    a = np.abs(x).max(axis=1); first = int(np.argmax(a > 1e-3)) if a.max() > 0 else 0
    if first > SR * 0.03: note.append(f"{first / SR * 1000:.0f} ms de silence au début")
    N = int(round(bars * 4 * 60 / bpm * SR))
    y = np.zeros((N, 2), dtype=np.float32); y[:min(N, len(x))] = x[:min(N, len(x))]
    # saut au point de bouclage : différence fin -> début comparée au mouvement normal du signal
    d = np.abs(np.diff(y.mean(axis=1))); typ = np.percentile(d, 99) + 1e-6
    jump = abs(float(y[-1].mean() - y[0].mean()))
    click = jump > 2.5 * typ and jump > 0.02
    if click:
        note.append(f"saut de {jump:.2f} au point de bouclage : fondu 2 ms appliqué")
        f = int(0.002 * SR); y[:f] *= np.linspace(0, 1, f)[:, None]; y[-f:] *= np.linspace(1, 0, f)[:, None]
    pk = float(np.abs(y).max()); rms = float(np.sqrt((y ** 2).mean()))
    pk_db = 20 * math.log10(pk + 1e-9); rms_db = 20 * math.log10(rms + 1e-9)
    if pk_db > -0.1: note.append(f"crête {pk_db:.1f} dBFS (écrêtage probable)")
    if rms_db < -35: note.append(f"niveau très faible ({rms_db:.0f} dB RMS)")
    est = (None, None, 0)
    nk = key_from_name(orig) if role in ("bass", "instru") else None
    if role in ("bass", "instru") and rms > 1e-4: est = estimate_key(y)
    out = OUT / "loops" / f"{fid}_{ROLE_FR[role]}.ogg"
    sf.write(out, y, SR, format="OGG", subtype="VORBIS")
    env = np.abs(y).max(axis=1); seg = np.array_split(env, 96); wave = [round(float(s.max()) if len(s) else 0, 3) for s in seg]
    words = (orig + " " + p.name).lower()
    loops.append(dict(id=f"{fid}_{ROLE_FR[role]}", family=fid, role=role, file=f"loops/{out.name}", bpm=bpm, bars=bars, length=N,
                      peakDb=round(pk_db, 1), rmsDb=round(rms_db, 1), wave=wave, source=p.name, words=words, nameKey=list(nk) if nk else None, keyEst=[est[0], est[1], round(float(est[2]), 2)]))
    fams.setdefault(fid, dict(id=fid, bpm=bpm, key=key)); 
    if key: fams[fid]["key"] = key
    for n in note: issues.append((p.name, n))
    print(p.name[:60], bars, "mesures", "; ".join(note))

# tonalités : annoncée sinon estimée (basse + instru) ; contrôle de cohérence
keyrep, retune = [], []
for fid, f in sorted(fams.items()):
    tonal = [l for l in loops if l["family"] == fid and l["role"] in ("bass", "instru") and l["keyEst"][0] is not None]
    est = max(tonal, key=lambda l: l["keyEst"][2])["keyEst"] if tonal else [None, None, 0]
    if f["key"]:
        r, sc = parse_key(f["key"]); f["root"], f["scale"], f["keySource"] = r, sc, "annoncée"
        if est[0] is not None and est[2] > 0.6:
            rel = (r + (3 if sc == "minor" else -3)) % 12   # relatif majeur / mineur : même gamme
            same = (est[0] == r and est[1] == sc) or (est[0] == rel and est[1] != sc)
            if not same: keyrep.append((fid, f["key"], keyname(est[0], est[1]), est[2]))
    else:
        f["root"], f["scale"], f["keySource"] = est[0], est[1], "estimée"
    f["keyName"] = keyname(f["root"], f["scale"])
    # stems dont le nom indique une autre tonalité : transposés vers la tonalité de la famille (au plus proche, ±6 demi-tons)
    for l in loops:
        if l["family"] != fid: continue
        if l.get("nameKey") and f["root"] is not None and f["keySource"] == "annoncée":
            r0, sc0 = l["nameKey"]
            if sc0 != f["scale"]:
                if (r0 + (3 if sc0 == "minor" else -3)) % 12 == f["root"]: continue   # relatif : même gamme, rien à faire
                retune.append((l["id"], keyname(r0, sc0), f["keyName"], 0)); continue   # mode différent : signalé, pas transposé
            sh = (f["root"] - r0 + 6) % 12 - 6
            if sh: l["suggestShift"] = sh; retune.append((l["id"], keyname(*l["nameKey"]), f["keyName"], sh))
    words = " ".join(l["words"] for l in loops if l["family"] == fid)
    f["style"] = next((s for s, ws in STYLE_WORDS if any(w in words for w in ws)), "Urbain")
    f["bars"] = max(l["bars"] for l in loops if l["family"] == fid)
for l in loops: l.pop("words"); l.pop("nameKey", None)
lib = dict(name="LOOPY Starter", version=1, sampleRate=SR, roles=["drums", "top", "bass", "perc", "instru"],
           families=[fams[k] for k in sorted(fams)], loops=loops)
(OUT / "library.json").write_text(json.dumps(lib, ensure_ascii=False, separators=(",", ":")), encoding="utf-8")

size = sum(p.stat().st_size for p in (OUT / "loops").glob("*.ogg")) / 1e6
r = [f"# LOOPY — contrôle des boucles\n", f"{len(loops)} boucles, {len(fams)} familles, {size:.1f} Mo en Ogg Vorbis.\n",
     "## Familles\n", "| Famille | BPM | Tonalité | Source tonalité | Style | Mesures |", "|---|---|---|---|---|---|"]
r += [f"| {f['id']} | {f['bpm']} | {f['keyName']} | {f['keySource']} | {f['style']} | {f['bars']} |" for f in lib["families"]]
r += ["\n## Points relevés (corrigés automatiquement quand c'est possible)\n"] + ([f"- **{n}** : {t}" for n, t in issues] or ["- aucun"])
r += ["\n## Tonalité annoncée différente de l'analyse (à vérifier à l'oreille)\n"] + ([f"- {fid} : annoncée {a}, analyse {b} (confiance {c:.2f})" for fid, a, b, c in keyrep] or ["- aucune"])
r += ["\n## Stems dont le nom indique une autre tonalité que leur famille (laissés tels quels, à vérifier à l'oreille ; réglage TRANSPO de la piste pour corriger)\n"] + ([f"- {i} : {a} dans une famille en {b} (correction possible : {sh:+d} demi-tons)" if sh else f"- {i} : {a} dans une famille en {b} (majeur/mineur différent, non transposé : à vérifier)" for i, a, b, sh in retune] or ["- aucun"])
REPORT.write_text("\n".join(r) + "\n", encoding="utf-8")
print(len(loops), "boucles", round(size, 1), "Mo")
