#!/usr/bin/env python3
"""Génère presets/factory.json : les presets d'usine de Shake It.

Chaque preset : nom, section, modèle, note de référence (MIDI), tenue conseillée
et valeurs des paramètres (mêmes identifiants que source/Params.h).
Les noms sont originaux, sans nom d'artiste ni de marque.
Règle maison : chaque nouvelle version ajoute au moins 20 presets.
"""
import json
import pathlib
import random

random.seed(808)

SECTIONS = ["808 · classiques", "808 · modernes", "Sub", "Moog-style", "Bass", "Samples 808"]
MODELS = {"808": 0, "Sub": 1, "Moog": 2, "Pluck": 3, "Sample": 4}
DRIVE = {"soft": 0, "hard": 1, "fold": 2}
NOTE_NAMES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]


def note_name(n):
    return f"{NOTE_NAMES[n % 12]}{n // 12 - 1}"


def p(name, section, model, root, outfit=0, **kw):
    params = {
        "tune": 0.0, "glide": 120.0, "glideMode": 1, "punch": 0.5, "decay": 1.5,
        "drive": 0.0, "driveType": 0, "output": -3.0, "harm": 0.0, "tone": 18000.0,
        "reso": 0.0, "attack": 1.0, "release": 120.0, "sustain": 0.0, "sample": 0, "model": MODELS[model],
    }
    for k, v in kw.items():
        if k == "driveType":
            v = DRIVE[v]
        params[k] = v
    return {"name": name, "section": section, "root": root, "rootName": note_name(root),
            "outfit": outfit, "params": params}


presets = []
S1, S2, S3, S4, S5 = SECTIONS[:5]

# ---------------------------------------------------------------- 808 · classiques (30)
classic = [
    # nom, note, punch, decay, drive, type, harm, tone, glide
    ("Boom Propre", 29, 0.45, 2.4, 0.0, "soft", 0.10, 18000, 90),
    ("Long Dimanche", 31, 0.35, 4.5, 0.0, "soft", 0.05, 16000, 140),
    ("Courte Sèche", 33, 0.70, 0.45, 0.05, "soft", 0.15, 18000, 60),
    ("Rondeur", 28, 0.25, 2.0, 0.0, "soft", 0.0, 9000, 120),
    ("Coup de Poing", 30, 0.85, 1.2, 0.15, "soft", 0.20, 18000, 80),
    ("Trap Maison", 29, 0.55, 2.8, 0.25, "soft", 0.25, 18000, 110),
    ("Velours Bas", 26, 0.30, 3.2, 0.0, "soft", 0.0, 6000, 150),
    ("Brique", 31, 0.65, 1.6, 0.45, "soft", 0.30, 15000, 100),
    ("Grain Chaud", 29, 0.50, 2.2, 0.35, "soft", 0.35, 12000, 120),
    ("Asphalte", 27, 0.60, 2.6, 0.55, "hard", 0.20, 14000, 120),
    ("Trois Temps", 32, 0.50, 0.9, 0.10, "soft", 0.10, 18000, 70),
    ("Plafond Bas", 24, 0.40, 3.8, 0.0, "soft", 0.15, 10000, 160),
    ("Battement", 30, 0.75, 0.7, 0.20, "soft", 0.10, 18000, 60),
    ("Basse Ville", 29, 0.45, 3.0, 0.30, "soft", 0.40, 16000, 130),
    ("Lourde Nuit", 26, 0.35, 5.0, 0.20, "soft", 0.30, 11000, 180),
    ("Caoutchouc", 31, 0.90, 1.4, 0.0, "soft", 0.05, 18000, 90),
    ("Granite", 28, 0.55, 2.0, 0.65, "hard", 0.25, 13000, 110),
    ("Brume Sous Sol", 25, 0.20, 4.2, 0.10, "soft", 0.0, 5000, 200),
    ("Cloche Basse", 33, 0.60, 1.8, 0.15, "soft", 0.55, 18000, 90),
    ("Studio Sept", 29, 0.50, 2.5, 0.20, "soft", 0.30, 17000, 120),
    ("Tambour Plein", 30, 0.80, 1.0, 0.30, "soft", 0.20, 18000, 70),
    ("Mi-Longue", 28, 0.45, 1.7, 0.10, "soft", 0.15, 15000, 100),
    ("Bitume Chaud", 27, 0.55, 2.4, 0.50, "soft", 0.45, 12000, 140),
    ("Pied Lourd", 26, 0.70, 2.0, 0.35, "hard", 0.20, 14000, 100),
    ("Ombre Ronde", 29, 0.30, 3.4, 0.0, "soft", 0.10, 7000, 150),
    ("Claque", 31, 0.95, 0.6, 0.25, "hard", 0.10, 18000, 60),
    ("Cave Humide", 24, 0.40, 4.0, 0.25, "soft", 0.20, 8000, 170),
    ("Saturée Douce", 29, 0.50, 2.2, 0.70, "soft", 0.30, 13000, 120),
    ("Fond de Cale", 23, 0.35, 5.5, 0.15, "soft", 0.25, 9000, 200),
    ("Classique 29", 29, 0.50, 2.0, 0.15, "soft", 0.20, 18000, 110),
]
for i, (n, r, pu, d, dr, dt, h, t, g) in enumerate(classic):
    presets.append(p(n, S1, "808", r, outfit=i % 3, punch=pu, decay=d, drive=dr, driveType=dt,
                     harm=h, tone=float(t), glide=float(g), release=180.0))

# ---------------------------------------------------------------- 808 · modernes (30)
modern = [
    # drill : glides longs, sauts d'octave
    ("Glisse Drill", 30, 0.55, 3.0, 0.35, "soft", 0.35, 16000, 260, "drill"),
    ("Octave Volée", 29, 0.60, 2.6, 0.30, "soft", 0.30, 15000, 340, "drill"),
    ("Toboggan", 31, 0.50, 3.4, 0.25, "soft", 0.25, 14000, 420, "drill"),
    ("Pente Raide", 28, 0.65, 2.8, 0.45, "hard", 0.30, 14000, 220, "drill"),
    ("Slide Froid", 27, 0.45, 3.6, 0.20, "soft", 0.40, 12000, 380, "drill"),
    ("Long Couloir", 26, 0.40, 4.5, 0.30, "soft", 0.35, 11000, 500, "drill"),
    ("Virage Sec", 30, 0.70, 2.2, 0.40, "soft", 0.25, 16000, 180, "drill"),
    ("Pluie Grise", 29, 0.50, 3.2, 0.25, "soft", 0.45, 10000, 300, "drill"),
    ("Monte Descend", 31, 0.55, 2.9, 0.35, "soft", 0.30, 15000, 280, "drill"),
    ("Escalier", 28, 0.60, 2.4, 0.30, "hard", 0.25, 15000, 240, "drill"),
    # Detroit : attaques sèches, courtes
    ("Rebond Sec", 33, 0.95, 0.35, 0.30, "hard", 0.20, 18000, 40, "detroit"),
    ("Coup Court", 31, 0.90, 0.30, 0.20, "soft", 0.15, 18000, 30, "detroit"),
    ("Moteur Ville", 32, 0.85, 0.45, 0.40, "hard", 0.30, 17000, 50, "detroit"),
    ("Pas Pressé", 30, 1.00, 0.25, 0.25, "soft", 0.10, 18000, 30, "detroit"),
    ("Tic Basse", 34, 0.90, 0.40, 0.35, "hard", 0.25, 18000, 40, "detroit"),
    ("Carrosserie", 29, 0.85, 0.55, 0.45, "hard", 0.35, 16000, 50, "detroit"),
    ("Sprint", 33, 0.95, 0.28, 0.15, "soft", 0.10, 18000, 30, "detroit"),
    ("Hachoir", 31, 0.80, 0.50, 0.50, "hard", 0.20, 15000, 40, "detroit"),
    ("Trottoir", 30, 0.90, 0.38, 0.30, "soft", 0.25, 17000, 30, "detroit"),
    ("Frein à Main", 32, 1.00, 0.32, 0.40, "hard", 0.30, 18000, 40, "detroit"),
    # actuel : textures, distorsion
    ("Papier Verre", 29, 0.60, 2.2, 0.80, "hard", 0.50, 12000, 140, "dist"),
    ("Pliage", 28, 0.55, 2.4, 0.60, "fold", 0.30, 14000, 160, "dist"),
    ("Néon Sale", 30, 0.65, 1.8, 0.75, "soft", 0.60, 13000, 120, "dist"),
    ("Fer Rouillé", 27, 0.50, 2.8, 0.90, "hard", 0.40, 10000, 150, "dist"),
    ("Origami", 29, 0.60, 2.0, 0.45, "fold", 0.25, 16000, 130, "dist"),
    ("Crache Feu", 31, 0.75, 1.5, 1.00, "soft", 0.55, 11000, 100, "dist"),
    ("Sable Noir", 26, 0.45, 3.0, 0.70, "soft", 0.70, 9000, 180, "dist"),
    ("Circuit Ouvert", 28, 0.60, 2.2, 0.55, "fold", 0.45, 13000, 140, "dist"),
    ("Tôle", 30, 0.70, 1.6, 0.85, "hard", 0.35, 14000, 110, "dist"),
    ("Fumée Grasse", 27, 0.50, 2.6, 0.65, "soft", 0.65, 9500, 170, "dist"),
]
for i, (n, r, pu, d, dr, dt, h, t, g, kind) in enumerate(modern):
    gm = 0 if kind == "drill" else 1          # drill : glide toujours (portamento sur chaque note)
    rel = 90.0 if kind == "detroit" else 200.0
    presets.append(p(n, S2, "808", r, outfit=(i + 1) % 3, punch=pu, decay=d, drive=dr, driveType=dt,
                     harm=h, tone=float(t), glide=float(g), glideMode=gm, release=rel))

# ---------------------------------------------------------------- Sub (15)
subs = [
    ("Sinus Profond", 24, 0.0, 8.0, 0.0, 0.0, 18000, 4.0),
    ("Plancher", 26, 0.10, 8.0, 0.0, 0.0, 14000, 3.0),
    ("Feutre", 28, 0.0, 6.0, 0.0, 0.0, 600, 8.0),
    ("Coussin", 29, 0.05, 7.0, 0.0, 0.10, 900, 10.0),
    ("Petit Haut-Parleur", 29, 0.10, 6.0, 0.10, 0.60, 18000, 3.0),
    ("Téléphone Bas", 31, 0.10, 5.0, 0.15, 0.80, 18000, 3.0),
    ("Sub Rond", 27, 0.15, 8.0, 0.0, 0.15, 3000, 5.0),
    ("Vibration", 25, 0.20, 6.5, 0.05, 0.20, 5000, 4.0),
    ("Tapis", 28, 0.0, 8.0, 0.0, 0.05, 1500, 12.0),
    ("Sous-Marin", 23, 0.05, 8.0, 0.0, 0.10, 1200, 6.0),
    ("Chaleur", 29, 0.10, 7.0, 0.25, 0.30, 4000, 4.0),
    ("Barre Grave", 26, 0.20, 6.0, 0.20, 0.45, 18000, 2.0),
    ("Doux Nuage", 30, 0.0, 7.5, 0.0, 0.0, 800, 20.0),
    ("Fondation", 24, 0.15, 8.0, 0.10, 0.25, 8000, 3.0),
    ("Pression", 27, 0.25, 6.0, 0.30, 0.35, 10000, 3.0),
]
for i, (n, r, pu, d, dr, h, t, a) in enumerate(subs):
    presets.append(p(n, S3, "Sub", r, outfit=(i + 2) % 3, punch=pu, decay=d, drive=dr, harm=h,
                     tone=float(t), attack=a, release=220.0, glide=100.0))

# ---------------------------------------------------------------- Moog-style (10)
moogs = [
    ("Filtre Gras", 36, 0.6, 1.2, 0.0, 0.25, 600, 0.45),
    ("Pluck Analogique", 38, 0.8, 0.5, 0.0, 0.0, 450, 0.55),
    ("Carré Rond", 36, 0.4, 2.0, 0.1, 1.0, 900, 0.30),
    ("Résonance", 34, 0.7, 0.8, 0.0, 0.2, 380, 0.80),
    ("Mono Funk", 40, 0.9, 0.35, 0.15, 0.4, 500, 0.60),
    ("Lisse", 33, 0.3, 3.0, 0.0, 0.5, 1200, 0.20),
    ("Couac", 38, 1.0, 0.4, 0.2, 0.1, 300, 0.85),
    ("Acier Tiède", 35, 0.5, 1.5, 0.3, 0.6, 700, 0.40),
    ("Spirale", 36, 0.75, 0.9, 0.0, 0.3, 420, 0.70),
    ("Bas du Clavier", 31, 0.5, 2.2, 0.1, 0.5, 550, 0.35),
]
for i, (n, r, pu, d, dr, h, t, rs) in enumerate(moogs):
    presets.append(p(n, S4, "Moog", r, outfit=i % 3, punch=pu, decay=d, drive=dr, harm=h,
                     tone=float(t), reso=rs, release=90.0, glide=80.0, output=4.0))

# ---------------------------------------------------------------- Bass (10)
basses = [
    ("Corde Pincée", 40, "Pluck", 0.0, 2.5, 0.0, 0.2, 9000),
    ("Doigt Rond", 38, "Pluck", 0.0, 3.0, 0.0, 0.0, 5000),
    ("Électrique", 40, "Pluck", 0.0, 2.0, 0.2, 0.5, 14000),
    ("Mat", 36, "Pluck", 0.0, 1.5, 0.0, 0.0, 2500),
    ("Médiator", 40, "Pluck", 0.0, 1.8, 0.1, 0.3, 16000),
    ("Synthé Bouchon", 36, "Moog", 0.6, 0.6, 0.0, 0.0, 800),
    ("Synthé Velours", 33, "Moog", 0.3, 2.5, 0.0, 0.5, 1000),
    ("Fretless Imaginaire", 38, "Pluck", 0.0, 3.5, 0.0, 0.1, 6000),
    ("Synthé Mordant", 36, "Moog", 0.8, 0.7, 0.35, 0.2, 650),
    ("Basse Studio", 40, "Pluck", 0.0, 2.2, 0.05, 0.25, 11000),
]
for i, (n, r, m, pu, d, dr, h, t) in enumerate(basses):
    extra = {"reso": 0.35} if m == "Moog" else {}
    presets.append(p(n, S5, m, r, outfit=(i + 1) % 3, punch=pu, decay=d, drive=dr, harm=h,
                     tone=float(t), release=120.0, glide=60.0, output=(2.0 if m == "Moog" else -2.0), **extra))

# ---------------------------------------------------------------- v0.1.3 : +20 (10 Sub, 5 Moog, 5 Bass)
subs2 = [
    ("Sous-Sol", 25, 0.10, 8.0, 0.0, 0.05, 2500, 4.0), ("Velours Grave", 27, 0.05, 7.5, 0.0, 0.10, 1100, 9.0),
    ("Rumeur", 24, 0.20, 7.0, 0.10, 0.20, 6000, 3.0), ("Basse Fumée", 28, 0.10, 6.5, 0.15, 0.35, 3500, 5.0),
    ("Respiration", 26, 0.0, 8.0, 0.0, 0.0, 700, 15.0), ("Poids Lourd", 24, 0.30, 7.0, 0.25, 0.30, 9000, 2.0),
    ("Mur de Grave", 25, 0.25, 7.5, 0.35, 0.40, 12000, 2.5), ("Coton", 29, 0.0, 6.0, 0.0, 0.05, 650, 14.0),
    ("Club Bas", 27, 0.20, 6.0, 0.20, 0.25, 7000, 3.0), ("Tremblement", 23, 0.15, 8.0, 0.05, 0.15, 4500, 4.0),
]
for i, (n, r, pu, d, dr, h, t, a) in enumerate(subs2):
    presets.append(p(n, S3, "Sub", r, outfit=(i + 1) % 3, punch=pu, decay=d, drive=dr, harm=h,
                     tone=float(t), attack=a, release=220.0, glide=100.0))
moogs2 = [
    ("Filtre Ouvert", 36, 0.7, 1.0, 0.1, 0.3, 1100, 0.50), ("Mono Gras", 34, 0.6, 1.6, 0.2, 0.5, 750, 0.45),
    ("Rebond Analogique", 38, 0.85, 0.45, 0.05, 0.15, 520, 0.65), ("Velours Moog", 33, 0.35, 2.6, 0.0, 0.6, 950, 0.25),
    ("Couac Doux", 37, 0.8, 0.5, 0.1, 0.2, 400, 0.75),
]
for i, (n, r, pu, d, dr, h, t, rs) in enumerate(moogs2):
    presets.append(p(n, S4, "Moog", r, outfit=(i + 2) % 3, punch=pu, decay=d, drive=dr, harm=h,
                     tone=float(t), reso=rs, release=90.0, glide=80.0, output=4.0))
basses2 = [
    ("Pouce Rond", 38, "Pluck", 0.0, 2.8, 0.0, 0.1, 4500), ("Corde Claire", 40, "Pluck", 0.0, 2.0, 0.05, 0.4, 15000),
    ("Synthé Tiède", 35, "Moog", 0.4, 1.5, 0.1, 0.3, 900), ("Basse Soul", 38, "Pluck", 0.0, 2.4, 0.0, 0.2, 7000),
    ("Synthé Grognon", 36, "Moog", 0.7, 0.8, 0.4, 0.3, 700),
]
for i, (n, r, m, pu, d, dr, h, t) in enumerate(basses2):
    extra = {"reso": 0.35} if m == "Moog" else {}
    presets.append(p(n, S5, m, r, outfit=i % 3, punch=pu, decay=d, drive=dr, harm=h,
                     tone=float(t), release=120.0, glide=60.0, output=(2.0 if m == "Moog" else -2.0), **extra))

# v0.1.3 : master à 0 dB par défaut -> tous les niveaux de preset baissent de 3 dB (plus de marge, presets cohérents)
for x in presets: x["params"]["output"] = round(x["params"]["output"] - 3.0, 1)

# ---------------------------------------------------------------- v0.2.0 : +20 presets « Samples 808 » (banque fournie par Ghislain)
# le son vient du sample : enveloppe ouverte (Sustain 100 %), le Decay du sample fait la queue ; racine = note mesurée du sample
import re as _re
_tab = (pathlib.Path(__file__).resolve().parent.parent / "source" / "engine" / "SampleTable.h").read_text(encoding="utf-8")
SAMPLES = [(m.group(1), float(m.group(2))) for m in _re.finditer(r'\{ "([^"]+)", ([0-9.]+)f,', _tab)]
SIDX = {n: i for i, (n, _) in enumerate(SAMPLES)}
# anciens noms (« 808 01 », « Bass 01 ») -> index : les samples ont été renommés en 0.4.1
SIDX.update({f"808 {i + 1:02d}": i for i in range(37)}); SIDX.update({f"Bass {i + 1:02d}": 37 + i for i in range(10)})
smp = [
    # nom du preset, sample, glide, drive, harm, tone, release
    ("Échantillon Rond", "808 01", 90, 0.0, 0.0, 18000, 160), ("Grosse Caisse Longue", "808 24", 120, 0.0, 0.0, 18000, 220),
    ("Bitume Lent", "808 28", 140, 0.15, 0.1, 16000, 240), ("Abysse Sample", "808 30", 160, 0.0, 0.0, 9000, 260),
    ("Distorsion Douce", "808 26", 110, 0.35, 0.2, 15000, 200), ("Roulement Court", "808 12", 60, 0.0, 0.0, 18000, 120),
    ("Coup Sec Pro", "808 13", 70, 0.1, 0.0, 18000, 120), ("Ville Basse", "808 19", 120, 0.2, 0.15, 14000, 200),
    ("Ancienne École", "808 23", 100, 0.0, 0.05, 12000, 180), ("Classique Chaud", "808 27", 110, 0.25, 0.2, 13000, 200),
    ("Glisse Lourde", "808 25", 260, 0.1, 0.1, 18000, 220), ("Bloc Béton", "808 29", 120, 0.45, 0.3, 14000, 200),
    ("Plaine Grave", "808 32", 130, 0.0, 0.0, 10000, 240), ("Gros Moteur", "808 33", 140, 0.3, 0.25, 15000, 240),
    ("Nuit Profonde", "808 34", 150, 0.0, 0.0, 8000, 260), ("Basse Sample 1", "Bass 01", 90, 0.0, 0.0, 18000, 180),
    ("Basse Sample 2", "Bass 04", 100, 0.1, 0.05, 16000, 200), ("Basse Sample 3", "Bass 06", 100, 0.0, 0.0, 14000, 200),
    ("Basse Sample 4", "Bass 03", 110, 0.2, 0.1, 15000, 200), ("Brillance Sample", "808 31", 80, 0.15, 0.3, 18000, 160),
]
for i, (n, sname, g, dr, h, t, rel) in enumerate(smp):
    idx = SIDX[sname]; rt = int(round(SAMPLES[idx][1]))
    presets.append(p(n, SECTIONS[5], "Sample", rt + 12 if rt < 30 else rt, outfit=i % 3, sample=idx, sustain=1.0, decay=8.0, punch=0.0,
                     drive=dr, harm=h, tone=float(t), glide=float(g), release=float(rel), attack=0.5, output=-6.0))

# ---------------------------------------------------------------- v0.3.0 : +20 presets (danseuse choisie par le modèle dans l'interface)
_o = len(presets)
m3 = [("Cinéa Drill", 30, 0.85, 1.1, 0.35, "soft", 0.20, 16000, 70, 0), ("Baggy Orange", 29, 0.70, 1.6, 0.45, "fold", 0.30, 14000, 110, 1),
      ("Toit de Bruxelles", 31, 0.90, 0.9, 0.25, "soft", 0.15, 18000, 60, 0), ("Glisse Moderne", 28, 0.65, 2.0, 0.55, "hard", 0.35, 13000, 160, 1),
      ("Pointe Sèche", 33, 1.00, 0.45, 0.30, "hard", 0.25, 18000, 40, 1), ("Grave Cinéma", 26, 0.55, 2.6, 0.40, "soft", 0.45, 10000, 150, 1)]
for n, r, pu, d, dr, dt, h, t, g, gm in m3:
    presets.append(p(n, S2, "808", r, punch=pu, decay=d, drive=dr, driveType=dt, harm=h, tone=float(t), glide=float(g), glideMode=gm, release=180.0))
for n, r, pu, d, dr, h, t, a in [("Ceylon Profond", 24, 0.10, 8.0, 0.0, 0.05, 3000, 4.0), ("Onde Lente", 26, 0.0, 7.5, 0.0, 0.0, 900, 10.0),
                                  ("Sub Satin", 27, 0.15, 7.0, 0.10, 0.20, 5000, 3.0), ("Cale Profonde", 23, 0.25, 8.0, 0.20, 0.25, 8000, 2.0)]:
    presets.append(p(n, S3, "Sub", r, punch=pu, decay=d, drive=dr, harm=h, tone=float(t), attack=a, release=220.0, glide=100.0))
for n, r, pu, d, dr, h, t, rs in [("Léa Analogique", 36, 0.75, 0.9, 0.10, 0.3, 1000, 0.55), ("Bulle Champagne", 38, 0.80, 0.6, 0.05, 0.2, 1400, 0.45),
                                   ("Filtre Nerveux", 35, 0.90, 0.5, 0.25, 0.4, 600, 0.70), ("Moog Nocturne", 33, 0.40, 2.2, 0.0, 0.5, 800, 0.30)]:
    presets.append(p(n, S4, "Moog", r, punch=pu, decay=d, drive=dr, harm=h, tone=float(t), reso=rs, release=90.0, glide=80.0, output=4.0))
for n, r, pu, d, dr, h, t in [("Emi Groove", 38, 0.0, 2.6, 0.0, 0.15, 6000), ("Survêtement Vert", 40, 0.0, 2.2, 0.05, 0.3, 11000), ("Pouce Funky", 37, 0.0, 1.8, 0.10, 0.25, 8000)]:
    presets.append(p(n, S5, "Pluck", r, punch=pu, decay=d, drive=dr, harm=h, tone=float(t), release=120.0, glide=60.0, output=-2.0))
for n, sname, g, dr, h, t, rel in [("Nova Sample", "808 20", 110, 0.1, 0.05, 16000, 200), ("Minuit Sample", "808 27", 140, 0.0, 0.0, 9000, 240),
                                    ("Short Bleu", "Bass 04", 90, 0.15, 0.1, 15000, 180)]:
    idx = SIDX[sname]; rt = int(round(SAMPLES[idx][1]))
    presets.append(p(n, SECTIONS[5], "Sample", rt + 12 if rt < 30 else rt, sample=idx, sustain=1.0, decay=8.0, punch=0.0,
                     drive=dr, harm=h, tone=float(t), glide=float(g), release=float(rel), attack=0.5, output=-6.0))
for x in presets[_o:]:
    if x["params"]["model"] != 4: x["params"]["output"] = round(x["params"]["output"] - 3.0, 1)
assert len(presets) == 155, len(presets)
# ---------------------------------------------------------------- v0.3.2 : +20 presets
_o = len(presets)
for n, r, pu, d, dr, dt, h, t, g, gm in [("Cinéa Nuit", 30, 0.8, 1.2, 0.3, "soft", 0.2, 15000, 80, 0), ("Orange Glide", 29, 0.7, 1.8, 0.4, "fold", 0.3, 13000, 140, 1),
      ("Bruxelles Drill", 31, 0.95, 0.8, 0.35, "hard", 0.2, 17000, 50, 0), ("Trap Velours", 28, 0.6, 2.2, 0.3, "soft", 0.35, 12000, 120, 1),
      ("Kick Glissé", 33, 1.0, 0.5, 0.25, "hard", 0.2, 18000, 60, 1), ("Grave Long", 26, 0.5, 2.8, 0.35, "soft", 0.4, 10000, 160, 1)]:
    presets.append(p(n, S2, "808", r, punch=pu, decay=d, drive=dr, driveType=dt, harm=h, tone=float(t), glide=float(g), glideMode=gm, release=180.0))
for n, r, pu, d, dr, h, t, a in [("Ceylon Lune", 24, 0.1, 8.0, 0.0, 0.05, 2500, 5.0), ("Onde Douce", 26, 0.0, 7.0, 0.0, 0.0, 1100, 8.0),
                                  ("Sub Coton", 27, 0.15, 7.0, 0.1, 0.15, 4500, 3.0), ("Abysse", 23, 0.25, 8.0, 0.2, 0.2, 7000, 2.0)]:
    presets.append(p(n, S3, "Sub", r, punch=pu, decay=d, drive=dr, harm=h, tone=float(t), attack=a, release=220.0, glide=100.0))
for n, r, pu, d, dr, h, t, rs in [("Léa Vintage", 36, 0.7, 1.0, 0.1, 0.3, 900, 0.5), ("Soie Moog", 38, 0.75, 0.7, 0.05, 0.2, 1300, 0.4),
                                   ("Résonance Vive", 35, 0.9, 0.5, 0.2, 0.4, 700, 0.65), ("Moog Brume", 33, 0.45, 2.0, 0.0, 0.5, 850, 0.3)]:
    presets.append(p(n, S4, "Moog", r, punch=pu, decay=d, drive=dr, harm=h, tone=float(t), reso=rs, release=90.0, glide=80.0, output=4.0))
for n, r, pu, d, dr, h, t in [("Emi Funk", 38, 0.0, 2.4, 0.0, 0.2, 7000), ("Basse Jogging", 40, 0.0, 2.0, 0.05, 0.3, 10000), ("Doigt Velours", 37, 0.0, 1.6, 0.1, 0.2, 8000)]:
    presets.append(p(n, S5, "Pluck", r, punch=pu, decay=d, drive=dr, harm=h, tone=float(t), release=120.0, glide=60.0, output=-2.0))
for n, sname, g, dr, h, t, rel in [("Nova Bleue", "808 20", 120, 0.1, 0.05, 15000, 200), ("Sample Minuit", "808 27", 130, 0.0, 0.0, 9500, 230), ("Short Nova", "Bass 04", 90, 0.1, 0.1, 14000, 180)]:
    idx = SIDX[sname]; rt = int(round(SAMPLES[idx][1]))
    presets.append(p(n, SECTIONS[5], "Sample", rt + 12 if rt < 30 else rt, sample=idx, sustain=1.0, decay=8.0, punch=0.0,
                     drive=dr, harm=h, tone=float(t), glide=float(g), release=float(rel), attack=0.5, output=-6.0))
for x in presets[_o:]:
    if x["params"]["model"] != 4: x["params"]["output"] = round(x["params"]["output"] - 3.0, 1)
assert len(presets) == 175, len(presets)
# ---------------------------------------------------------------- v0.4.0 : +20 presets (variantes calibrées des familles existantes)
_o = len(presets)
for n, r, pu, d, dr, dt, g in [("Twerk Lourd", 30, 0.9, 1.4, 0.35, "soft", 90), ("Tanga Glide", 29, 0.7, 2.0, 0.3, "soft", 160), ("Shorty Boom", 28, 1.0, 1.0, 0.4, "hard", 60),
      ("String Drill", 31, 0.95, 0.7, 0.3, "hard", 50), ("Nuit Twerk", 27, 0.6, 2.4, 0.3, "soft", 140), ("Booty Bass", 30, 0.8, 1.6, 0.45, "fold", 100),
      ("Bounce Rapide", 32, 1.0, 0.6, 0.25, "hard", 40), ("Glisse Profonde", 26, 0.5, 2.6, 0.3, "soft", 180)]:
    presets.append(p(n, S2, "808", r, punch=pu, decay=d, drive=dr, driveType=dt, harm=0.25, tone=15000.0, glide=float(g), glideMode=1, release=180.0))
for n, r, pu, d, t in [("Sub Velouté", 24, 0.1, 7.5, 3000), ("Sub Respire", 26, 0.15, 7.0, 4000), ("Grave Doux", 25, 0.05, 8.0, 2000), ("Sub Club", 27, 0.25, 6.5, 6000)]:
    presets.append(p(n, S3, "Sub", r, punch=pu, decay=d, drive=0.1, harm=0.1, tone=float(t), attack=3.0, release=220.0, glide=100.0))
for n, r, pu, d, t, rs in [("Moog Shake", 36, 0.8, 0.8, 1100, 0.5), ("Filtre Danse", 35, 0.85, 0.6, 800, 0.6), ("Moog Rond", 34, 0.5, 1.8, 900, 0.35), ("Acide Doux", 37, 0.9, 0.5, 1300, 0.7)]:
    presets.append(p(n, S4, "Moog", r, punch=pu, decay=d, drive=0.1, harm=0.3, tone=float(t), reso=rs, release=90.0, glide=80.0, output=4.0))
for n, r, d, t in [("Pluck Booty", 38, 2.2, 7000), ("Basse Hanches", 40, 1.8, 9000), ("Pouce Shake", 37, 2.0, 8000), ("Rebond Funk", 39, 1.6, 10000)]:
    presets.append(p(n, S5, "Pluck", r, punch=0.0, decay=d, drive=0.05, harm=0.25, tone=float(t), release=120.0, glide=60.0, output=-2.0))
for x in presets[_o:]:
    x["params"]["output"] = round(x["params"]["output"] - 3.0, 1)
assert len(presets) == 195, len(presets)

# ---------------------------------------------------------------- v0.4.1 : un preset par sample, nommé comme le sample (mode SAMPLE = liste de presets)
for idx, (sname, root) in enumerate(SAMPLES):
    rt = int(round(root))
    presets.append(p(sname, SECTIONS[5], "Sample", rt + 12 if rt < 30 else rt, sample=idx, sustain=1.0, decay=8.0, punch=0.0,
                     drive=0.0, harm=0.0, tone=18000.0, glide=100.0, release=200.0, attack=0.5, output=-9.0))
assert len(presets) == 242, len(presets)
import collections as _c; _d = [k for k, v in _c.Counter(x["name"] for x in presets).items() if v > 1]; assert not _d, _d

out = pathlib.Path(__file__).resolve().parent.parent / "presets" / "factory.json"
out.write_text(json.dumps({"version": 1, "presets": presets}, ensure_ascii=False, indent=1), encoding="utf-8")
print(f"{len(presets)} presets -> {out}")

# Copie C++ pour le test du moteur (tests/EngineTest.cpp, sans JUCE)
inc = pathlib.Path(__file__).resolve().parent.parent / "tests" / "factory_presets.inc"
lines = ["// Généré par tools/generate_factory_presets.py — ne pas modifier à la main"]
for x in presets:
    q = x["params"]
    lines.append('{ "%s", %d, %d, %.3ff, %.3ff, %d, %.3ff, %.3ff, %.3ff, %d, %.3ff, %.3ff, %.3ff, %.3ff, %.3ff, %.3ff, %.3ff, %d },' % (
        x["name"].replace('"', ''), x["root"], q["model"], q["tune"], q["glide"], q["glideMode"], q["punch"],
        q["decay"], q["drive"], q["driveType"], q["output"], q["harm"], q["tone"], q["reso"], q["attack"], q["release"], q["sustain"], q["sample"]))
inc.write_text("\n".join(lines) + "\n", encoding="utf-8")
