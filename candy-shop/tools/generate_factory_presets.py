#!/usr/bin/env python3
"""Génère presets/factory.json (presets d'usine de Candy Shop) et tests/factory_presets.inc.

8 bonbons × 15 presets (120 au total) + 5 kits de boîte à rythmes (le kit est un réglage de chaque preset).
Les noms sont originaux, sans marque.
"""
import json
import pathlib

ALGO = {"mallet": 0, "synth": 1, "fm": 2}
WAVE = {"sine": 0, "tri": 1, "saw": 2, "square": 3}
CHORD = {"": 0, "maj": 1, "min": 2, "maj7": 3, "m7": 4, "sus4": 5, "power": 6, "add9": 7}
NOTE_NAMES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]
KITS = ["Bocal", "Sucre Sec", "Caramel Mou", "Pétillant", "Mécanique"]

CANDIES = [
    ("fraise", "Plug Seed Pack"), ("banane", "Marimbas"), ("cola", "Synths"), ("violet", "Pads"),
    ("cerise", "Percussion"), ("sucette", "Sucette"), ("carres", "Carrés fruités"), ("lacets", "Lacets acidulés"),
]


def note_name(n):
    return f"{NOTE_NAMES[n % 12]}{n // 12 - 1}"


def base():
    return {"algo": 1, "wave": 2, "detune": 8.0, "unison": 2, "fmRatio": 3.5, "fmAmount": 0.0, "fmDecay": 0.4,
            "noise": 0.0, "pitchDrop": 0.0, "tune": 0.0, "attack": 2.0, "decay": 300.0, "sustain": 0.7,
            "release": 250.0, "tone": 0.0, "cutoff": 8000.0, "reso": 0.1, "fenv": 0.3, "fdecay": 250.0,
            "space": 0.2, "chorus": 0.0, "level": -6.0, "velSens": 0.6, "chord": 0, "arpOn": 0, "arpRate": 3,
            "arpMode": 0, "arpOct": 1, "arpGate": 0.6, "kit": 0, "drumLevel": -4.0}


presets = []


def add(candy, name, root, kit=0, **kw):
    q = base()
    for k, v in kw.items():
        if k == "algo":
            v = ALGO[v]
        if k == "wave":
            v = WAVE[v]
        if k == "chord":
            v = CHORD[v]
        q[k] = float(v) if isinstance(v, float) else v
    q["kit"] = kit
    label = dict(CANDIES)[candy]
    presets.append({"name": name, "candy": candy, "section": label, "root": root, "rootName": note_name(root), "params": q})


# ---------------- 1. Plug Seed Pack (fraise) : 15 cloches plugg, FM cristallines & accents stéréo
for n, r, rt, amt, dec, drop, sp, ch, det, tn, kit in [
    ("Graine Brillante", 72, 3.5, 0.56, 0.38, 0, 0.28, 0.18, 6.0, 0.22, 3),
    ("Cloche Plugg", 72, 2.0, 0.62, 0.65, 0, 0.34, 0.22, 5.0, 0.18, 0),
    ("Fraise Fizz", 76, 5.0, 0.46, 0.28, 2, 0.24, 0.15, 7.0, 0.28, 3),
    ("Paillette", 79, 7.0, 0.36, 0.20, 0, 0.38, 0.25, 8.0, 0.35, 1),
    ("Tintement Rose", 72, 3.0, 0.68, 0.92, 0, 0.44, 0.26, 6.0, 0.15, 0),
    ("Pop Sucré", 67, 1.5, 0.52, 0.18, 7, 0.18, 0.12, 4.0, 0.15, 3),
    ("Semence", 69, 4.0, 0.42, 0.52, 0, 0.32, 0.18, 6.0, 0.20, 4),
    ("Accent Fête", 64, 1.0, 0.78, 0.14, 12, 0.14, 0.10, 4.0, 0.25, 3),
    ("Bulle Rouge", 74, 2.5, 0.34, 0.42, 3, 0.28, 0.20, 5.0, 0.18, 0),
    ("Plugg Nuit", 67, 3.5, 0.64, 1.18, 0, 0.52, 0.32, 9.0, 0.10, 2),
    ("Cloche Saphir", 72, 4.0, 0.58, 0.85, 0, 0.48, 0.35, 8.0, 0.30, 0),
    ("Étoile FM", 76, 6.0, 0.48, 0.45, 0, 0.42, 0.28, 7.0, 0.32, 3),
    ("Bell Glacée", 79, 3.0, 0.52, 0.75, 0, 0.55, 0.38, 9.0, 0.42, 1),
    ("Sirop Plugg", 69, 2.0, 0.72, 0.32, 4, 0.26, 0.16, 6.0, 0.08, 2),
    ("Cloche Velvet", 67, 1.5, 0.44, 0.95, 0, 0.50, 0.30, 8.0, -0.10, 0),
]:
    add("fraise", n, r, kit, algo="fm", fmRatio=rt, fmAmount=amt, fmDecay=dec, pitchDrop=drop,
        unison=2, detune=det, attack=1.0, decay=340 + dec * 950, sustain=0.0, release=360.0,
        cutoff=12500.0, fenv=0.12, space=sp, chorus=ch, level=-8.0, tone=tn, velSens=0.68)

# ---------------- 2. Marimbas (banane) : 15 maillets physiques (palissandre, kalimba, vibraphone, balafon)
for n, r, dec, tn, sp, ch, drop, kit in [
    ("Marimba Rond", 60, 0.38, 0.02, 0.24, 0.06, 0, 0),
    ("Banane Rebond", 64, 0.28, 0.28, 0.18, 0.08, 1, 3),
    ("Bois Doux", 57, 0.52, -0.35, 0.28, 0.10, 0, 0),
    ("Marimba Sec", 60, 0.18, 0.22, 0.08, 0.0, 0, 1),
    ("Tropique", 67, 0.44, 0.38, 0.36, 0.14, 0, 2),
    ("Lame Douce", 55, 0.62, -0.22, 0.34, 0.12, 0, 0),
    ("Rebondissant", 62, 0.24, 0.48, 0.22, 0.08, 2, 3),
    ("Marimba Lointain", 60, 0.48, -0.10, 0.58, 0.22, 0, 2),
    ("Kalimba Jaune", 69, 0.34, 0.65, 0.28, 0.10, 0, 1),
    ("Grave Bois", 48, 0.72, -0.32, 0.22, 0.06, 0, 4),
    ("Vibraphone Satin", 60, 1.05, 0.08, 0.46, 0.38, 0, 2),
    ("Kalimba Solaire", 72, 0.42, 0.78, 0.32, 0.12, 0, 3),
    ("Balafon Doux", 59, 0.32, -0.18, 0.26, 0.08, 0, 0),
    ("Xylo Cristal", 74, 0.20, 0.55, 0.24, 0.05, 0, 1),
    ("Gamelan Sucré", 67, 0.88, 0.45, 0.52, 0.30, 0, 2),
]:
    add("banane", n, r, kit, algo="mallet", fmDecay=dec, tone=tn, space=sp, chorus=ch, pitchDrop=drop,
        attack=0.5, decay=max(260.0, dec * 1450.0), sustain=0.0, release=240.0, level=-6.0, velSens=0.72)

# ---------------- 3. Synths (cola) : 15 leads, supersaws, PWM & basses pétillantes
for n, r, w, det, un, cut, fe, fdec, rs, sp, ch, tn, sus, rel, kit in [
    ("Cola Pétillant", 72, "saw", 14, 3, 2700, 0.52, 230, 0.24, 0.24, 0.26, 0.12, 0.78, 220, 3),
    ("Bulles Lead", 72, "square", 11, 2, 3200, 0.44, 210, 0.22, 0.20, 0.28, 0.10, 0.75, 220, 3),
    ("Sirop Vif", 76, "saw", 19, 3, 2100, 0.58, 260, 0.32, 0.28, 0.30, 0.14, 0.76, 240, 0),
    ("Gazeux", 69, "saw", 9, 2, 4200, 0.34, 220, 0.14, 0.32, 0.24, 0.18, 0.74, 240, 1),
    ("Capsule", 72, "square", 5, 1, 2400, 0.54, 190, 0.38, 0.14, 0.16, 0.05, 0.72, 180, 4),
    ("Néon Sucre", 74, "saw", 22, 3, 3500, 0.46, 250, 0.18, 0.36, 0.34, 0.20, 0.80, 260, 3),
    ("Zeste", 77, "tri", 7, 2, 6400, 0.22, 200, 0.10, 0.24, 0.22, 0.16, 0.78, 220, 0),
    ("Effervescent", 72, "saw", 16, 3, 1750, 0.68, 220, 0.46, 0.25, 0.28, 0.12, 0.74, 210, 3),
    ("Soda Rétro", 67, "square", 12, 2, 2900, 0.32, 240, 0.20, 0.28, 0.32, -0.05, 0.76, 240, 2),
    ("Pétille Grave", 60, "saw", 10, 3, 1350, 0.58, 240, 0.28, 0.18, 0.18, -0.10, 0.76, 200, 4),
    ("Supersaw Club", 72, "saw", 24, 3, 4400, 0.45, 280, 0.18, 0.34, 0.40, 0.22, 0.85, 280, 3),
    ("Acide Doux", 60, "saw", 6, 1, 950, 0.78, 170, 0.62, 0.18, 0.15, 0.08, 0.65, 180, 4),
    ("PWM Néon", 69, "square", 15, 3, 2800, 0.40, 260, 0.24, 0.32, 0.42, 0.15, 0.82, 260, 3),
    ("Pluck Pétillant", 72, "saw", 12, 2, 1600, 0.72, 160, 0.28, 0.30, 0.22, 0.20, 0.15, 220, 0),
    ("Sub Cola", 48, "sine", 5, 2, 1400, 0.40, 180, 0.16, 0.06, 0.08, -0.35, 0.88, 180, 4),
]:
    add("cola", n, r, kit, algo="synth", wave=w, detune=float(det), unison=un, cutoff=float(cut),
        fenv=fe, fdecay=float(fdec), reso=rs, attack=2.0, decay=420.0, sustain=sus, release=float(rel),
        space=sp, chorus=ch, tone=tn, level=-9.0, velSens=0.62)

# ---------------- 4. Pads (violet) : 15 nappes stéréo riches, chorales & planantes
for n, r, w, det, att, rel, cut, sp, ch, tn, rs, kit in [
    ("Violet Souple", 60, "saw", 18, 550, 1100, 2100, 0.52, 0.55, 0.05, 0.12, 2),
    ("Nuage Mauve", 60, "tri", 11, 800, 1400, 3400, 0.62, 0.62, 0.10, 0.10, 2),
    ("Guimauve", 57, "saw", 21, 420, 950, 1500, 0.48, 0.48, -0.10, 0.14, 0),
    ("Coloré", 64, "square", 14, 480, 1100, 2500, 0.54, 0.54, 0.12, 0.12, 1),
    ("Velours Raisin", 55, "saw", 12, 950, 1500, 1100, 0.58, 0.42, -0.22, 0.12, 2),
    ("Aube Sucrée", 67, "tri", 9, 750, 1300, 5200, 0.68, 0.64, 0.18, 0.08, 0),
    ("Doux Halo", 60, "sine", 7, 900, 1500, 6200, 0.72, 0.72, 0.12, 0.06, 2),
    ("Pastel", 62, "saw", 16, 650, 1200, 2800, 0.60, 0.58, 0.10, 0.10, 1),
    ("Lavande", 59, "square", 18, 550, 1200, 1800, 0.52, 0.50, -0.05, 0.15, 4),
    ("Gelée Planante", 60, "saw", 22, 1200, 1600, 2300, 0.78, 0.68, 0.08, 0.10, 2),
    ("Nuage Stellaire", 64, "saw", 20, 850, 1500, 3200, 0.75, 0.76, 0.22, 0.12, 2),
    ("Soie Nocturne", 57, "square", 15, 700, 1300, 1700, 0.64, 0.62, -0.15, 0.14, 0),
    ("Brume d'Ambre", 62, "tri", 13, 420, 1250, 3800, 0.66, 0.56, 0.04, 0.10, 1),
    ("Chœur Sucré", 60, "square", 19, 900, 1450, 2400, 0.72, 0.74, 0.06, 0.18, 2),
    ("Horizon Mauve", 67, "saw", 22, 1000, 1600, 4200, 0.80, 0.70, 0.20, 0.12, 0),
]:
    add("violet", n, r, kit, algo="synth", wave=w, detune=float(det), unison=3, attack=float(att), decay=800.0, sustain=0.85,
        release=float(rel), cutoff=float(cut), fenv=0.14, fdecay=650.0, reso=rs, space=sp, chorus=ch, tone=tn, level=-4.0, velSens=0.32)

# ---------------- 5. Percussion (cerise) : 15 plucks synth & cloches FM courtes
for n, r, algo, w, dec, cut, fe, nz, drop, sp, ch, tn, fm_r, fm_a, kit in [
    ("Cerise Pluck", 72, "synth", "saw", 190, 1650, 0.80, 0.0, 0, 0.20, 0.12, 0.15, 3.0, 0.0, 3),
    ("Blip Brillant", 79, "synth", "square", 95, 3200, 0.62, 0.0, 0, 0.18, 0.10, 0.20, 3.0, 0.0, 3),
    ("Noyau", 60, "fm", "sine", 160, 9500, 0.0, 0.0, 5, 0.18, 0.08, 0.12, 5.0, 0.48, 0),
    ("Tic Sucré", 84, "synth", "square", 65, 5200, 0.50, 0.08, 0, 0.14, 0.05, 0.25, 3.0, 0.0, 4),
    ("Goutte", 72, "fm", "sine", 210, 9500, 0.0, 0.0, 12, 0.24, 0.10, 0.10, 4.0, 0.46, 1),
    ("Craquant", 67, "synth", "saw", 125, 2200, 0.88, 0.20, 0, 0.16, 0.12, 0.18, 3.0, 0.0, 3),
    ("Perle Rouge", 76, "fm", "sine", 270, 9500, 0.0, 0.0, 0, 0.26, 0.15, 0.22, 3.0, 0.45, 0),
    ("Tom Bonbon", 48, "synth", "sine", 230, 3200, 0.22, 0.04, 14, 0.15, 0.0, -0.15, 3.0, 0.0, 2),
    ("Clochette", 84, "fm", "sine", 310, 9500, 0.0, 0.0, 0, 0.30, 0.18, 0.28, 4.0, 0.50, 1),
    ("Pincée Vive", 64, "synth", "tri", 145, 4200, 0.72, 0.0, 2, 0.20, 0.12, 0.18, 3.0, 0.0, 3),
    ("Cloc Cristal", 79, "fm", "sine", 220, 11000, 0.0, 0.0, 0, 0.32, 0.20, 0.35, 6.0, 0.42, 0),
    ("Goutte Profonde", 60, "fm", "sine", 260, 8000, 0.0, 0.0, 15, 0.24, 0.08, -0.10, 2.0, 0.55, 2),
    ("Bois Claqué", 67, "mallet", "sine", 160, 9000, 0.0, 0.0, 2, 0.18, 0.0, 0.25, 3.0, 0.0, 1),
    ("Pulse Laser", 74, "synth", "saw", 110, 2400, 0.85, 0.0, 18, 0.22, 0.14, 0.20, 3.0, 0.0, 4),
    ("Mini Bell", 81, "fm", "sine", 290, 10500, 0.0, 0.0, 0, 0.34, 0.22, 0.30, 3.5, 0.52, 0),
]:
    extra = {"fmRatio": fm_r, "fmAmount": fm_a, "fmDecay": dec / 1000.0 * 0.85} if algo in ("fm", "mallet") else {}
    add("cerise", n, r, kit, algo=algo, wave=w, attack=0.5, decay=float(dec), sustain=0.0, release=95.0,
        cutoff=float(cut), fenv=fe, fdecay=float(dec) * 0.65, noise=nz, pitchDrop=drop, unison=1,
        space=sp, chorus=ch, tone=tn, level=-7.0, velSens=0.75, **extra)

# ---------------- 6. Sucette (sucette) : 15 leads mélodiques chantants & veloutés
for n, r, w, un, det, cut, att, sp, ch, tn, fe, rs, kit in [
    ("Sucette Douce", 72, "tri", 2, 5, 5200, 10, 0.32, 0.24, 0.08, 0.20, 0.10, 0),
    ("Spirale", 72, "square", 2, 7, 3600, 5, 0.28, 0.32, 0.12, 0.28, 0.16, 1),
    ("Mélodie Rose", 76, "saw", 2, 9, 3000, 8, 0.36, 0.28, 0.10, 0.30, 0.16, 0),
    ("Bâton Sucré", 69, "square", 1, 0, 2200, 3, 0.22, 0.10, -0.05, 0.35, 0.20, 4),
    ("Flûte Bonbon", 74, "sine", 1, 0, 7400, 38, 0.42, 0.32, 0.10, 0.12, 0.08, 2),
    ("Chant Caramel", 67, "tri", 2, 6, 3300, 24, 0.38, 0.42, 0.06, 0.22, 0.12, 2),
    ("Tourbillon", 72, "saw", 3, 12, 4000, 6, 0.34, 0.44, 0.16, 0.26, 0.14, 3),
    ("Sifflet", 84, "sine", 1, 0, 9200, 15, 0.34, 0.12, 0.18, 0.10, 0.08, 1),
    ("Lead Barbe à Papa", 72, "square", 3, 10, 2800, 12, 0.46, 0.52, 0.05, 0.24, 0.16, 2),
    ("Sucette Rétro", 67, "square", 2, 5, 2000, 4, 0.24, 0.18, -0.08, 0.30, 0.20, 4),
    ("Flûte Velours", 74, "sine", 2, 4, 6500, 30, 0.48, 0.36, -0.06, 0.15, 0.10, 2),
    ("Miel Doré", 69, "saw", 2, 8, 2600, 14, 0.38, 0.34, 0.02, 0.32, 0.18, 0),
    ("Néon Pastel", 76, "square", 3, 13, 3800, 8, 0.42, 0.48, 0.18, 0.28, 0.16, 3),
    ("Satin Lead", 71, "tri", 3, 9, 4400, 16, 0.40, 0.40, 0.10, 0.22, 0.12, 1),
    ("Écho Bonbon", 72, "saw", 2, 10, 3200, 6, 0.55, 0.38, 0.14, 0.36, 0.22, 3),
]:
    add("sucette", n, r, kit, algo="synth", wave=w, unison=un, detune=float(det), cutoff=float(cut), attack=float(att),
        decay=520.0, sustain=0.80, release=320.0, fenv=fe, fdecay=260.0, reso=rs, space=sp, chorus=ch, tone=tn, level=-8.0)

# ---------------- 7. Carrés fruités (carres) : 15 accords jouables & stabs néo-soul / club
for n, r, chd, w, un, det, dec, sus, cut, fe, sp, cho, tn, kit in [
    ("Carré Majeur", 60, "maj", "saw", 2, 10, 380, 0.24, 2400, 0.46, 0.28, 0.28, 0.08, 0),
    ("Carré Mineur", 60, "min", "saw", 2, 10, 380, 0.24, 2300, 0.46, 0.28, 0.28, 0.06, 0),
    ("Fruit Sept", 60, "maj7", "square", 2, 9, 440, 0.28, 2800, 0.42, 0.34, 0.32, 0.10, 1),
    ("Acidulé m7", 57, "m7", "saw", 2, 11, 340, 0.22, 2000, 0.48, 0.32, 0.28, 0.08, 2),
    ("Suspendu", 62, "sus4", "tri", 2, 8, 480, 0.30, 4200, 0.36, 0.38, 0.34, 0.12, 0),
    ("Coup de Quinte", 55, "power", "saw", 3, 14, 280, 0.18, 1750, 0.52, 0.20, 0.22, 0.04, 4),
    ("Neuvième Douce", 60, "add9", "tri", 2, 9, 540, 0.32, 3600, 0.38, 0.42, 0.38, 0.12, 2),
    ("Stab Fruité", 64, "min", "square", 3, 12, 190, 0.12, 2200, 0.55, 0.20, 0.24, 0.16, 3),
    ("Accord Gelée", 59, "maj7", "saw", 3, 14, 640, 0.34, 1850, 0.44, 0.48, 0.42, 0.05, 2),
    ("Pop Accords", 62, "maj", "square", 2, 10, 240, 0.20, 3200, 0.45, 0.24, 0.26, 0.14, 3),
    ("Néo-Soul m7", 57, "m7", "tri", 2, 8, 560, 0.36, 2600, 0.34, 0.44, 0.45, -0.05, 2),
    ("Gospelline", 60, "add9", "saw", 3, 13, 460, 0.26, 2500, 0.48, 0.36, 0.36, 0.10, 0),
    ("Soie Add9", 62, "add9", "square", 3, 12, 580, 0.35, 2900, 0.38, 0.46, 0.48, 0.08, 1),
    ("Stab Club", 60, "min", "saw", 3, 16, 170, 0.08, 1900, 0.65, 0.22, 0.25, 0.20, 3),
    ("Velours Maj7", 59, "maj7", "tri", 3, 11, 700, 0.42, 3400, 0.30, 0.52, 0.50, 0.04, 2),
]:
    add("carres", n, r, kit, algo="synth", wave=w, chord=chd, unison=un, detune=float(det), attack=2.0,
        decay=float(dec), sustain=sus, release=280.0, cutoff=float(cut), fenv=fe, fdecay=float(dec) * 0.72,
        reso=0.16, space=sp, chorus=cho, tone=tn, level=-13.0)

# ---------------- 8. Lacets acidulés (lacets) : 15 arpèges élastiques & mélodiques calés tempo
for n, r, algo, rate, mode, octs, gate, w, chd, cut, fe, sp, cho, tn, fm_r, fm_a, fm_d, kit in [
    ("Lacet Montant", 60, "synth", 3, 0, 2, 0.52, "saw", "", 2500, 0.52, 0.28, 0.24, 0.12, 3.5, 0.0, 0.4, 3),
    ("Élastique", 60, "synth", 3, 2, 2, 0.60, "square", "", 2900, 0.48, 0.28, 0.26, 0.10, 3.5, 0.0, 0.4, 3),
    ("Spaghetti Acide", 57, "synth", 5, 0, 1, 0.42, "saw", "min", 1750, 0.58, 0.22, 0.18, 0.14, 3.5, 0.0, 0.4, 4),
    ("Ficelle Triolet", 60, "synth", 4, 2, 2, 0.52, "tri", "", 4200, 0.36, 0.30, 0.25, 0.10, 3.5, 0.0, 0.4, 0),
    ("Descente Sucrée", 64, "synth", 3, 1, 2, 0.60, "saw", "", 2700, 0.46, 0.30, 0.26, 0.12, 3.5, 0.0, 0.4, 1),
    ("Hasard Fruité", 60, "synth", 3, 3, 2, 0.50, "square", "maj", 3100, 0.45, 0.28, 0.24, 0.12, 3.5, 0.0, 0.4, 3),
    ("Lacet Lent", 60, "synth", 1, 0, 2, 0.72, "tri", "", 5200, 0.30, 0.36, 0.32, 0.08, 3.5, 0.0, 0.4, 2),
    ("Arpège Accord", 60, "synth", 3, 0, 1, 0.52, "saw", "m7", 2300, 0.50, 0.28, 0.26, 0.10, 3.5, 0.0, 0.4, 0),
    ("Rebond Acidulé", 62, "synth", 4, 4, 1, 0.46, "square", "", 2100, 0.54, 0.24, 0.22, 0.14, 3.5, 0.0, 0.4, 3),
    ("Tresse", 55, "synth", 3, 2, 3, 0.55, "saw", "sus4", 2600, 0.48, 0.30, 0.28, 0.12, 3.5, 0.0, 0.4, 4),
    ("Pluie d'Étoiles", 64, "fm", 3, 2, 2, 0.62, "sine", "maj7", 11000, 0.12, 0.45, 0.32, 0.28, 3.0, 0.52, 0.32, 0),
    ("Marimba Arp", 60, "mallet", 3, 0, 2, 0.58, "sine", "add9", 10000, 0.0, 0.32, 0.14, 0.22, 3.5, 0.0, 0.30, 1),
    ("Clochette Arp", 67, "fm", 4, 1, 2, 0.55, "sine", "", 11500, 0.10, 0.42, 0.28, 0.32, 4.0, 0.46, 0.24, 3),
    ("Ruban Néon", 60, "synth", 3, 2, 2, 0.58, "square", "m7", 2700, 0.52, 0.34, 0.38, 0.16, 3.5, 0.0, 0.4, 3),
    ("Galaxie Douce", 57, "synth", 2, 2, 3, 0.68, "tri", "add9", 4600, 0.34, 0.48, 0.40, 0.12, 3.5, 0.0, 0.4, 2),
]:
    add("lacets", n, r, kit, algo=algo, wave=w, chord=chd, arpOn=1, arpRate=rate, arpMode=mode, arpOct=octs,
        arpGate=gate, unison=2, detune=9.0, fmRatio=fm_r, fmAmount=fm_a, fmDecay=fm_d,
        attack=1.0, decay=230.0, sustain=(0.0 if algo != "synth" else 0.5), release=140.0,
        cutoff=float(cut), fenv=fe, fdecay=160.0, reso=0.28, space=sp, chorus=cho, tone=tn, level=-9.0)

# niveaux calibrés (tools/calibrate_levels.cpp) : chaque preset vers -6 dBFS
_lv = pathlib.Path(__file__).resolve().parent.parent / "presets" / "levels.json"
if _lv.exists():
    _levels = json.loads(_lv.read_text(encoding="utf-8"))
    for p in presets:
        if p["name"] in _levels:
            p["params"]["level"] = _levels[p["name"]]

assert len(presets) == 120, len(presets)
assert len({p["name"] for p in presets}) == len(presets), "noms en double"

root = pathlib.Path(__file__).resolve().parent.parent
(root / "presets" / "factory.json").write_text(json.dumps(
    {"version": 2, "candies": [{"id": c, "label": l} for c, l in CANDIES], "kits": KITS, "presets": presets},
    ensure_ascii=False, indent=1), encoding="utf-8")

ORDER = ["algo", "wave", "detune", "unison", "fmRatio", "fmAmount", "fmDecay", "noise", "pitchDrop", "tune", "attack",
         "decay", "sustain", "release", "tone", "cutoff", "reso", "fenv", "fdecay", "space", "chorus", "level", "velSens",
         "chord", "arpOn", "arpRate", "arpMode", "arpOct", "arpGate", "kit", "drumLevel"]
lines = ["// Généré par tools/generate_factory_presets.py — ne pas modifier à la main",
         "// nom, note, " + ", ".join(ORDER)]
for p in presets:
    q = p["params"]
    lines.append('{ "%s", %d, { %s } },' % (p["name"].replace('"', ""), p["root"], ", ".join("%.4ff" % float(q[k]) for k in ORDER)))
(root / "tests" / "factory_presets.inc").write_text("\n".join(lines) + "\n", encoding="utf-8")
print(f"{len(presets)} presets, {len(KITS)} kits")
