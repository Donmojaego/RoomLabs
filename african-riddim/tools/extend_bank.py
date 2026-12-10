#!/usr/bin/env python3
"""Ajoute à la banque de test les one-shots DonMoja (décembre 2026) et une sélection d'un tiers des packs « ARABIC ».
Usage : python3 tools/extend_bank.py <banque de test existante> <dossier des samples> <sortie>
La banque reste hors dépôt public (téléchargée par la CI depuis Drive). Les instruments ARABIC portent le suffixe
« _arab » (clé et nom) : à retirer avant commercialisation (droits tiers). Les longues prises de percussions
(bongo, claves, maracas, shaker) sont découpées en coups isolés (détection d'attaques)."""
import json, pathlib, re, struct, sys, glob, tempfile
import numpy as np, soundfile as sf
SRC_BANK, S, OUT = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2]), pathlib.Path(sys.argv[3])
# réutilise les fonctions de prepare_bank.py (chargement, coupe, racine, kits, écriture)
code = (pathlib.Path(__file__).parent / "prepare_bank.py").read_text(encoding="utf-8")
head = code.split("# ------------------------------------------------------------------ définition des instruments")[0]
body = code[code.index("# notes connues"): code.index("rep = {}; banks")]
g = {"__file__": str(pathlib.Path(__file__).parent / "prepare_bank.py")}; sys_argv = sys.argv; sys.argv = ["x", ".", ".", "."]; exec(head.replace("VCSL, ZIP, OUT = ", "_a, _b, _c = "), g); exec(body, g); sys.argv = sys_argv
SR, build_inst, write_bank, load = g["SR"], g["build_inst"], g["write_bank"], g["load"]

def read_bank(p):
    b = p.read_bytes(); assert b[:4] == b"AFRB"; _, sr, n = struct.unpack_from("<III", b, 4); o = 16; insts = []
    for _ in range(n):
        key, nz = struct.unpack_from("<32sI", b, o); o += 36; zs = []
        for _ in range(nz):
            zs.append(struct.unpack_from("<IIfBBBBI", b, o)); o += 20
        insts.append((key.rstrip(b"\0").decode(), zs))
    total, = struct.unpack_from("<I", b, o); o += 4
    pcm = np.frombuffer(b, "<i2", total, o).astype(np.float64) / 32767
    out = []
    for key, zs in insts:
        cache = {}; zones = []
        for st, ln, root, lo, hi, vlo, vhi, p in zs:
            if st not in cache: cache[st] = pcm[st:st + ln]
            zones.append(dict(x=cache[st], root=root, lo=lo, hi=hi, vlo=vlo, vhi=vhi, pitched=p))
        out.append((key, zones))
    return out

def F(*pat): return sorted(f for p in pat for f in glob.glob(str(S / p), recursive=True) if not pathlib.Path(f).name.startswith("._"))
ONE, SLZ, PRC, AR = "ONE SHOT 45 éléments by Donmoja", "PACK DEMO DONMOJA X SLIZ/Sliz_Amapiano_Pack_DEMO/One-Shots", "sample percussion by donmoja/Audio Files", "ARABIC"

def split_hits(path, maxn=8, dur=0.8):
    """une longue prise -> coups isolés (énergie sur 5 ms, montée > 12 dB au-dessus du fond local)"""
    x = load(path); h = int(.005 * SR); n = len(x) // h
    e = 10 * np.log10(np.array([np.mean(x[i*h:(i+1)*h] ** 2) for i in range(n)]) + 1e-12)
    pk = e.max(); ons = []; last = -10 ** 9
    for i in range(4, n):
        if e[i] > pk - 30 and e[i] - e[i-4:i].min() > 12 and i - last > int(.25 / .005):
            ons.append(i); last = i
    # garde les plus forts, répartis sur la prise
    ons = sorted(ons, key=lambda i: -e[i])[:maxn * 3]; ons = sorted(ons)[::max(1, len(ons) // maxn)][:maxn]
    d = pathlib.Path(tempfile.mkdtemp()); res = []
    for k, i in enumerate(ons):
        seg = x[max(0, i*h - int(.004*SR)): i*h + int(dur*SR)]
        f = d / f"{pathlib.Path(path).stem}_{k+1:02d}.wav"; sf.write(str(f), seg, SR); res.append(str(f))
    return res

def keyc(fl):
    """« Key C » sans octave dans le nom : lien temporaire nommé *_C3 (l'octave est corrigée par la mesure)"""
    d = pathlib.Path(tempfile.mkdtemp()); out = []
    for f in fl:
        t = d / (pathlib.Path(f).stem + "_C3.wav"); t.symlink_to(f); out.append(str(t))
    return out

DM = "One-shots DonMoja (ONE SHOT 45 éléments, sample percussion) — droits détenus par l'auteur"
SL = "Pack démo DonMoja x Sliz (amapiano) — droits à confirmer avec Sliz"
AB = "ARABIC (araabMUZIK Drum Kit Collection, Moled Drum Kit Vol.1) — tiers, À RETIRER avant commercialisation"
hits = []
for n in ("bongo_01", "bongo_02", "claves_01", "maracas_01", "shaker_01"): hits += split_hits(S / PRC / f"{n}.wav")
NEW = [
 ("ama_kit_t", "kit", F(f"{ONE}/KICK*/*.wav", f"{ONE}/SNARE*/*.wav", f"{ONE}/RIMSHOT*/*.wav", f"{ONE}/SHAKER*/*.wav", f"{SLZ}/Kicks/*.wav", f"{SLZ}/Snares/*.wav"), 1.2, DM + " / " + SL),
 ("ama_perc_t", "kit", F(f"{ONE}/PERCU*/*.wav", f"{SLZ}/Percs/*.wav", f"{SLZ}/FX/*fill*.wav"), 1.2, DM + " / " + SL),
 ("ama_log_t", "mel", F(f"{SLZ}/LogDrums/*.wav"), 1.4, SL),
 ("dm_saw_t", "mel", keyc(F(f"{ONE}/INSTRUMENT*/synth_saw_Key_C.wav")), 3.0, DM),
 ("dm_strings_t", "mel", keyc(F(f"{ONE}/INSTRUMENT*/synth_string_saw_Key_C.wav")), 3.0, DM),
 ("dm_mood_t", "mel", keyc(F(f"{ONE}/INSTRUMENT*/synth_mood_saw_Key_C.wav")), 3.0, DM),
 ("dm_pad_t", "mel", keyc(F(f"{ONE}/INSTRUMENT*/synth_ambiance_Key_C.wav")), 3.0, DM),
 ("dm_stab_t", "mel", F(f"{SLZ}/Melodics/*stab_01*.wav"), 2.0, SL),
 ("dm_sub_t", "mel", keyc(F(f"{ONE}/BASS*/sub_Key_C.wav")), 2.5, DM),
 ("dm_growl_t", "mel", keyc(F(f"{ONE}/BASS*/bass_rise_growl*.wav")), 2.5, DM),
 ("dm_vox_t", "kit", F(f"{ONE}/Vocal/*.wav", f"{ONE}/whispling/*.wav", f"{ONE}/INSTRUMENT*/whisper_shot.wav", f"{SLZ}/Vocals/*.wav"), 2.0, DM + " / " + SL),
 ("dm_main_t", "kit", hits, 1.2, DM),
 ("kit_arab", "kit", F(f"{AR}/**/Kick*/*.*", f"{AR}/**/Snare*/*.*", f"{AR}/**/Clap*/*.*", f"{AR}/**/*Hat*/*.*", f"{AR}/**/Crashes*/*.*")[:48], 1.5, AB),
 ("perc_arab", "kit", F(f"{AR}/**/Percussions/*.*", f"{AR}/**/Percs/*.*", f"{AR}/**/Live Drums/*.*"), 1.5, AB),
 ("vox_arab", "kit", F(f"{AR}/**/Vox/*.*", f"{AR}/**/Vocals/*.*", f"{AR}/**/SFX/*.*")[:40], 2.0, AB),
 ("b808_arab", "mel", F(f"{AR}/**/808*/*.*"), 2.5, AB),
]
insts = read_bank(SRC_BANK); have = {k for k, _ in insts}; rep = {}
for key, mode, files, maxs, lic in NEW:
    if not files: print("!! aucun fichier pour", key); continue
    zones, srcs, n = build_inst(key, mode, files, maxs)
    insts = [(k, z) for k, z in insts if k != key] + [(key, zones)]
    rep[key] = dict(mode=mode, licence=lic, sons=n, zones=len(zones),
                    fichiers=[re.sub(r"\.(wav|WAV)$", "", pathlib.Path(s).name) + ("_arab" if key.endswith("_arab") else "") for s in sorted(set(srcs))],
                    secondes=round(sum(len(z["x"]) for z in {id(z["x"]): z for z in zones}.values()) / SR, 1))
    print(f"{key:11s} {mode:3s} sons={n:3d} zones={len(zones):3d} {rep[key]['secondes']:6.1f}s")
OUT.mkdir(parents=True, exist_ok=True)
print("test :", round(write_bank(OUT / "AfricanRiddim_Test.afrb", insts) / 1e6, 2), "Mo")
(OUT / "bank_report_dec.json").write_text(json.dumps(rep, ensure_ascii=False, indent=1), encoding="utf-8")
