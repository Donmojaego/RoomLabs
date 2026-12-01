#!/usr/bin/env python3
"""Banque de samples de Shake It (mode SAMPLE).
Usage : python3 tools/prepare_samples.py <dossier des WAV> samples/
- mono, 32 kHz, 16 bits ; silence de début coupé ; 3 s max avec fondu de fin ; crête normalisée à -1 dBFS ;
- note fondamentale mesurée (autocorrélation sur la partie tenue) -> transposition juste sur le clavier ;
- noms neutres (aucun nom d'artiste) : « 808 01 », « Bass 01 »…
Sortie : samples/bank.bin (int16 bout à bout) + source/engine/SampleTable.h (nom, racine, début, longueur)."""
import pathlib, sys, math, re
import numpy as np
from scipy.io import wavfile
from scipy.signal import resample_poly
SRC, OUT = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
SR = 32000
def load(p):
    rate, x = wavfile.read(p)
    if x.dtype == np.int16: x = x / 32768.0
    elif x.dtype == np.int32: x = x / 2147483648.0
    elif x.dtype == np.uint8: x = (x - 128) / 128.0
    x = x.astype(np.float64)
    if x.ndim > 1: x = x.mean(axis=1)
    g = math.gcd(rate, SR); return resample_poly(x, SR // g, rate // g)
def root(x):
    a = np.abs(x); i0 = int(np.argmax(a > a.max() * .3))
    seg = x[i0 + int(.06 * SR): i0 + int(.5 * SR)]
    if len(seg) < 4000: seg = x[i0: i0 + 8000]
    seg = seg - seg.mean(); n = len(seg)
    f = np.fft.rfft(seg, 2 * n); ac = np.fft.irfft(f * np.conj(f))[:n]
    lo, hi = int(SR / 400), int(SR / 25)
    lag = lo + int(np.argmax(ac[lo:hi]))
    # garde la plus petite période qui explique presque autant (évite l'octave du dessous)
    for d in range(2, 5):
        l2 = round(lag / d)
        if l2 >= lo and ac[l2] > .85 * ac[lag]: lag = l2
    hz = SR / lag
    if lag <= lo + 1:   # autocorrélation au bord : pic du spectre à la place
        w = x[i0: i0 + SR] * np.hanning(len(x[i0: i0 + SR])); F = np.abs(np.fft.rfft(w, 8 * len(w))); fr = np.fft.rfftfreq(8 * len(w), 1 / SR)
        m = (fr > 25) & (fr < 500); hz = float(fr[m][np.argmax(F[m])])
    # affinage : pic du spectre (fenêtre longue, partie tenue) autour de l'estimation
    seg2 = x[i0 + int(.15 * SR): i0 + int(.75 * SR)]
    if len(seg2) > 3000:
        w = seg2 * np.hanning(len(seg2)); F = np.abs(np.fft.rfft(w, 32 * len(w))); fr = np.fft.rfftfreq(32 * len(w), 1 / SR)
        m = (fr > hz / 1.12) & (fr < hz * 1.12)
        if m.any(): hz = float(fr[m][np.argmax(F[m])])
    return 69 + 12 * math.log2(hz / 440), hz
files = sorted([p for p in SRC.rglob("*.wav") if not p.name.startswith("._") and "kick" not in p.name.lower()])
bank, rows, n808, nbass = [], [], 0, 0
off = 0
for p in files:
    x = load(p)
    a = np.abs(x); i0 = max(0, int(np.argmax(a > a.max() * .02)) - 16); x = x[i0:]
    x = x[: 3 * SR]
    fl = int(.05 * SR); x[-fl:] *= np.linspace(1, 0, fl)
    pk = np.abs(x).max()
    if pk < 1e-4: continue
    x = x / pk * 10 ** (-1 / 20)
    r, hz = root(x)
    is808 = "808" in p.name or "gucci" in p.name.lower()
    if is808: n808 += 1; name = f"808 {n808:02d}"
    else: nbass += 1; name = f"Bass {nbass:02d}"
    q = np.round(x * 32767).astype("<i2"); bank.append(q.tobytes())
    rows.append((name, r, off, len(q), p.name)); off += len(q)
    print(f"{name:9s} racine {r:6.2f} ({hz:6.1f} Hz) {len(q)/SR:4.2f} s  <- {p.name}")
OUT.mkdir(parents=True, exist_ok=True)
(OUT / "bank.bin").write_bytes(b"".join(bank))
h = ["#pragma once", "// Généré par tools/prepare_samples.py — ne pas modifier à la main.", "namespace shk::samples", "{",
     "struct Entry { const char* name; float root; int start, length; };", f"constexpr int kRate = {SR};",
     f"constexpr int kCount = {len(rows)};", "constexpr Entry kTable[kCount] = {"]
h += [f'    {{ "{n}", {r:.3f}f, {o}, {l} }},' for n, r, o, l, _ in rows] + ["};", "} // namespace shk::samples", ""]
pathlib.Path("source/engine/SampleTable.h").write_text("\n".join(h), encoding="utf-8")
(OUT / "SOURCES.txt").write_text("Banque fournie par Ghislain (pack « 808 », 01/12/2026), annoncée libre de droits.\n" + "\n".join(f"{n} <- {s}" for n, _, _, _, s in rows) + "\n", encoding="utf-8")
print(len(rows), "samples,", round(off * 2 / 1e6, 2), "Mo")
