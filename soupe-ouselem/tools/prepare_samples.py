#!/usr/bin/env python3
"""Sons de Ghislain (dossier « ONE SHOTS MP3 DONMOJA ») → 96 échantillons Ogg mono pour les recettes v0.3.0.
12 sachets (6 Soupe + 6 Ramen) × 8 sons. Note de référence estimée (YIN), début calé sur l'attaque,
6 s max avec fondu, niveau homogène (-18 dBFS RMS, crête ≤ -1 dBFS). Écrit assets/samples/sNN.ogg + samples.json."""
import sys, os, json, subprocess, numpy as np
SRC = sys.argv[1]; ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); OUT = os.path.join(ROOT, "assets", "samples")
os.makedirs(OUT, exist_ok=True)
F = lambda *n: [f"Flute/LS-HHI Flute {x}.mp3" for x in n]
FR = lambda *n: [f"Flute/LS-HHI Flute Riffs {x}.mp3" for x in n]
V = lambda *n: [f"Violon/LS-HHI Fiddle {x}.mp3" for x in n]
VR = lambda *n: [f"Violon/LS-HHI Fiddle Riff {x}.mp3" for x in n]
PLAN = {   # (mode, sachet) → 8 fichiers
    ("soupe", 1): V("A (02)", "A (03)", "A (04)", "A (05)", "A (06)", "B (02)", "B (03)", "B (05)"),
    ("soupe", 2): ["Harmonica/HARMONICA 2.mp3", "Harmonica/HARMONICA.mp3"] + [f"Harmonica/K01Harmonica84C-0{i}.mp3" for i in range(1, 7)],
    ("soupe", 3): ["Harmonica/glassE5.mp3", "Harmonica/glassF#4.mp3", "Harmonica/glassG4.mp3", "Flute/140_C_flutebell.mp3", "Flute/Recorder A#4.2.mp3",
                   "Flute/Recorder G4.1.mp3", "Flute/spitfluteA3-2.mp3", "Flute/LC_BC_Synth_C_Flutey_01.mp3"],
    ("soupe", 4): [f"Violon/VR_AVH_110_{x}.mp3" for x in ("A_Violin_01", "A_Violin_02", "Bm_Violin_02", "D_Violin", "Dbm_Violin_01", "Dbm_Violin_02", "Em_Violin", "Gbm_Violin")],
    ("soupe", 5): F("1 (06)", "1 (09)", "1 (10)", "2 (03)", "2 (05)", "2 (11)", "2 (14)", "3 (04)"),
    ("soupe", 6): ["Violon/Violin.mp3", "Violon/Violon1.mp3", "Violon/Violin3.mp3", "Violoncelle/831[kb]100_mandocello-sliding-chording.wav.mp3",
                   "Flute/LS-HHI Flute Chorus (02).mp3", "Flute/LS-HHI Flute Chorus (03).mp3", "Violon/LS-HHI Fiddle Riff 18.mp3", "Violon/LS-HHI Fiddle 02.mp3"],
    ("ramen", 1): V("C (01)", "C (03)", "C (04)", "C (05)", "C (07)", "D (01)", "D (02)", "D (03)"),
    ("ramen", 2): V("D (04)", "E (01)", "E (02)", "E (03)", "F (02)", "F (03)", "F (05)", "F (06)"),
    ("ramen", 3): FR("1 22", "1 23", "1 24", "1 25", "1 26", "1 35", "2 01", "2 02"),
    ("ramen", 4): F("3 (06)", "3 (08)", "3 (10)", "3 (11)", "3 (13)", "4 (04)", "4 (05)") + ["Flute/omni flute.mp3"],
    ("ramen", 5): VR("08", "10", "12", "14", "19", "20", "21", "25"),
    ("ramen", 6): VR("27", "Poly 01") + ["Flute/LS-HHI Flute Vib (03).mp3", "Flute/LS-HHI Flute Vib (05).mp3", "Flute/LS-HHI Flutes Riffs (06).mp3"] + FR("2 27", "2 46", "2 47"),
}
allf = [f for v in PLAN.values() for f in v]; assert len(allf) == 96 and len(set(allf)) == 96, (len(allf), len(set(allf)))
SR = 44100
def dec(p): return np.frombuffer(subprocess.run(["ffmpeg", "-v", "quiet", "-i", p, "-ac", "1", "-ar", str(SR), "-f", "f32le", "-"], capture_output=True).stdout, np.float32).copy()
def yin(x):
    n = len(x); env = np.convolve(np.abs(x), np.ones(2048) / 2048, "same"); c = int(np.argmax(env)); s = min(max(c, int(.05 * SR)), max(0, n - 8192)); fr = x[s:s + 8192]
    if len(fr) < 8192: return None
    W = 4096; tm = int(SR / 50); d = np.array([np.sum((fr[:W] - fr[t:t + W]) ** 2) for t in range(1, tm)]); cm = d * np.arange(1, tm) / np.maximum(np.cumsum(d), 1e-12); lo = int(SR / 2000)
    for t in range(lo, len(cm)):
        if cm[t] < 0.2:
            while t + 1 < len(cm) and cm[t + 1] < cm[t]: t += 1
            return SR / (t + 1)
    return None
meta = []
for k, ((mode, sachet), files) in enumerate(PLAN.items()):
    for j, f in enumerate(files):
        x = dec(os.path.join(SRC, f))
        thr = np.max(np.abs(x)) * 10 ** (-45 / 20); a = int(np.argmax(np.abs(x) > thr)); x = x[max(0, a - 64):]
        x = x[: 6 * SR]; fl = min(int(0.15 * SR), len(x) // 4); x[len(x) - fl:] *= np.linspace(1, 0, fl) ** 2
        x[:64] *= np.linspace(0, 1, 64)
        rms = np.sqrt(np.mean(x ** 2)) + 1e-9; g = min(10 ** (-18 / 20) / rms, 10 ** (-1 / 20) / (np.max(np.abs(x)) + 1e-9)); x *= g
        hz = yin(x); midi = int(round(69 + 12 * np.log2(hz / 440))) if hz else 60
        midi = max(36, min(96, midi))
        idx = len(meta); name = f"s{idx:02d}"
        p = subprocess.run(["ffmpeg", "-v", "quiet", "-y", "-f", "f32le", "-ar", str(SR), "-ac", "1", "-i", "-", "-c:a", "libvorbis", "-q:a", "4", "-fflags", "+bitexact", "-map_metadata", "-1", "-metadata", "artist=Room Labs Audio", "-metadata", "copyright=Room Labs Audio", "-metadata", "comment=RLA", os.path.join(OUT, name + ".ogg")], input=x.astype(np.float32).tobytes())
        assert p.returncode == 0
        meta.append({"id": idx, "file": name + ".ogg", "mode": mode, "sachet": sachet, "slot": j, "root": midi, "dur": round(len(x) / SR, 2), "source": f.split("/")[0]})
json.dump(meta, open(os.path.join(OUT, "samples.json"), "w"), indent=0)
tot = sum(os.path.getsize(os.path.join(OUT, m["file"])) for m in meta)
print(len(meta), "sons,", round(tot / 1e6, 2), "Mo")
