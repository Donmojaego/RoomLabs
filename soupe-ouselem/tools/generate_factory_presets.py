#!/usr/bin/env python3
"""Presets d'usine de « Ma petite soupe ouselem » : 6 sachets × 5 recettes.
Un sachet = un instrument + un module d'effet calé sur le tempo. Écrit presets/factory.json et tests/factory_presets.inc.
Règle maison : chaque nouvelle version ajoute au moins 20 presets."""
import json
import pathlib

INST = ["Violon", "Pad", "Piano", "Cloche", "Cordes", "Texture", "Basse", "Tambour", "Koto", "Shamisen", "Erhu", "Shakuhachi", "Gamelan", "Oud", "Taiko", "Sons de Ghislain"]
FX = ["Aucun", "Reverse", "Stutter", "Répétitions", "Découpage", "Étirement", "Filtre modulé", "Grain Delay"]
DIV = ["1/2", "1/4", "1/8", "1/16", "1/32", "1/4T", "1/8T", "1/16T"]
NOTE_NAMES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]
SACHETS = [
    (1, "Violon renversé", "violon"), (2, "Pad mijoté", "clavier"), (3, "Gouttes au sésame", "cloche"),
    (4, "Nouilles longues", "violon"), (5, "Bouillon d'arpèges", "onde"), (6, "Fond de bol", "tambour"),
]
presets = []


RAMEN_SACHETS = [
    (1, "Erhu renversé", "violon"), (2, "Koto mijoté", "clavier"), (3, "Gouttes de gamelan", "cloche"),
    (4, "Nouilles de bambou", "violon"), (5, "Bouillon de koto", "onde"), (6, "Fond de taiko", "tambour"),
]
MODE = "soupe"


def add(sachet, name, root, inst, fx, div, **kw):
    q = {"inst": INST.index(inst), "fx": FX.index(fx), "division": DIV.index(div), "reverseOn": 0, "stutterOn": 0,
         "mix": 0.5, "feedback": 0.2, "stretch": 0.15, "tone": 0.0, "damp": 0.4, "space": 0.3, "level": -6.0,
         "attack": 20.0, "decay": 800.0, "sustain": 0.8, "release": 600.0, "brightness": 0.5, "tune": 0.0,
         "arpOn": 0, "arpMode": 0, "arpOct": 1, "sample": 0}
    q.update({k: (float(v) if isinstance(v, float) else v) for k, v in kw.items()})
    s = (RAMEN_SACHETS if MODE == "ramen" else SACHETS)[sachet - 1]
    presets.append({"name": name, "mode": MODE, "sachet": sachet, "section": s[1], "icon": s[2], "root": root,
                    "rootName": f"{NOTE_NAMES[root % 12]}{root // 12 - 1}", "params": q})


# 01 Violon renversé : violon + reverse synchronisé
add(1, "Violon Renversé", 67, "Violon", "Reverse", "1/4", mix=0.7, space=0.35, attack=90.0, release=700.0)
add(1, "Archet Miroir", 64, "Violon", "Reverse", "1/2", mix=0.85, space=0.45, attack=150.0, release=1200.0, brightness=0.4)
add(1, "Retour Vif", 72, "Violon", "Reverse", "1/8", mix=0.6, space=0.25, attack=40.0, release=400.0, brightness=0.7)
add(1, "Grain d'Archet", 67, "Violon", "Grain Delay", "1/8", mix=0.55, feedback=0.7, space=0.4, attack=80.0)
add(1, "Violon Brumeux", 62, "Violon", "Reverse", "1/4T", mix=0.75, space=0.6, damp=0.7, attack=200.0, release=1500.0, reverseOn=0, tone=-0.3)

# 02 Pad mijoté : pad + stutter à divisions musicales
add(2, "Pad Mijoté", 60, "Pad", "Stutter", "1/16", mix=0.4, attack=400.0, release=1500.0, space=0.4)
add(2, "Frémissement", 60, "Pad", "Stutter", "1/32", mix=0.35, attack=300.0, release=1200.0, space=0.35, brightness=0.6)
add(2, "Bouillon Lent", 57, "Pad", "Stutter", "1/8T", mix=0.4, attack=600.0, release=2000.0, space=0.5, tone=-0.2)
add(2, "Piano Mijoté", 60, "Piano", "Stutter", "1/16", mix=0.35, attack=2.0, decay=1500.0, sustain=0.3, release=500.0, space=0.3)
add(2, "Pad Granité", 64, "Pad", "Grain Delay", "1/4", mix=0.5, feedback=0.75, attack=500.0, release=1800.0, space=0.5)

# 03 Gouttes au sésame : percussions « cloc » et « touc » + répétitions
add(3, "Gouttes au Sésame", 72, "Cloche", "Répétitions", "1/8", mix=0.5, feedback=0.55, space=0.3, brightness=0.4)
add(3, "Cloc Touc", 60, "Tambour", "Répétitions", "1/8T", mix=0.45, feedback=0.5, space=0.2, brightness=0.3)
add(3, "Pluie de Graines", 79, "Cloche", "Répétitions", "1/16", mix=0.55, feedback=0.65, space=0.35, brightness=0.2, damp=0.6)
add(3, "Goutte Lointaine", 76, "Cloche", "Répétitions", "1/4", mix=0.6, feedback=0.7, space=0.55, damp=0.75, brightness=0.6)
add(3, "Touc Grave", 48, "Tambour", "Répétitions", "1/4T", mix=0.4, feedback=0.45, space=0.25, brightness=0.5)

# 04 Nouilles longues : cordes ou texture + étirement et relâchement prolongé
add(4, "Nouilles Longues", 60, "Cordes", "Étirement", "1/4", mix=0.55, stretch=0.6, attack=300.0, release=3000.0, space=0.45)
add(4, "Fil Étiré", 67, "Cordes", "Étirement", "1/4", mix=0.7, stretch=0.85, attack=250.0, release=4000.0, space=0.5, brightness=0.6)
add(4, "Pâte Souple", 55, "Texture", "Étirement", "1/2", mix=0.6, stretch=0.7, attack=500.0, release=3500.0, space=0.55, tone=-0.2)
add(4, "Cordes Tirées", 64, "Cordes", "Grain Delay", "1/8", mix=0.45, feedback=0.8, attack=200.0, release=2500.0, space=0.4)
add(4, "Ramen Infini", 60, "Texture", "Étirement", "1/4", mix=0.8, stretch=0.95, attack=800.0, release=5000.0, space=0.65, damp=0.7)

# 05 Bouillon d'arpèges : texture jouée en arpège + découpage rythmique
add(5, "Bouillon d'Arpèges", 60, "Texture", "Découpage", "1/16", arpOn=1, mix=0.55, attack=5.0, decay=300.0, sustain=0.5, release=200.0, space=0.3)
add(5, "Bulles Montantes", 64, "Texture", "Découpage", "1/16T", arpOn=1, arpOct=2, mix=0.5, attack=5.0, decay=250.0, sustain=0.4, release=180.0, space=0.35, brightness=0.7)
add(5, "Mijotage Haché", 57, "Pad", "Découpage", "1/16", arpOn=1, mix=0.65, attack=10.0, release=250.0, space=0.25)
add(5, "Arpège Descendant", 67, "Texture", "Grain Delay", "1/8", arpOn=1, arpMode=1, arpOct=2, mix=0.45, feedback=0.6, attack=5.0, decay=300.0, sustain=0.4, release=200.0)
add(5, "Clavier Découpé", 60, "Piano", "Découpage", "1/8T", arpOn=1, mix=0.5, attack=2.0, decay=900.0, sustain=0.3, release=250.0, space=0.25)

# 06 Fond de bol : basse sourde et douce + filtre modulé
add(6, "Fond de Bol", 36, "Basse", "Filtre modulé", "1/4", mix=0.6, attack=10.0, release=300.0, space=0.1, brightness=0.4)
add(6, "Bouillon Grave", 33, "Basse", "Filtre modulé", "1/2", mix=0.7, attack=15.0, release=400.0, space=0.15, brightness=0.6)
add(6, "Sous la Cuillère", 38, "Basse", "Filtre modulé", "1/8", mix=0.5, attack=5.0, release=250.0, space=0.1, brightness=0.5)
add(6, "Touc Profond", 36, "Tambour", "Filtre modulé", "1/4T", mix=0.45, attack=1.0, release=200.0, space=0.15, brightness=0.6)
add(6, "Basse Feutrée", 40, "Basse", "Aucun", "1/4", mix=0.0, attack=20.0, release=350.0, space=0.1, brightness=0.25, tone=-0.3)

# ---------------------------------------------------------------------------
# Mon petit ramen (v0.1.1) : sonorités d'inspiration asiatique et orientale — 6 sachets × 4 recettes
MODE = "ramen"
add(1, "Erhu Renversé", 67, "Erhu", "Reverse", "1/4", mix=0.6, space=0.35, attack=60.0, release=800.0)
add(1, "Erhu du Soir", 64, "Erhu", "Grain Delay", "1/8", mix=0.4, feedback=0.55, space=0.45, attack=90.0, release=1200.0, brightness=0.4)
add(1, "Vièle Miroir", 69, "Erhu", "Reverse", "1/2", mix=0.7, space=0.5, attack=120.0, release=1500.0, damp=0.6)
add(1, "Oud Renversé", 57, "Oud", "Reverse", "1/4", mix=0.55, space=0.3, attack=2.0, decay=1500.0, sustain=0.0, release=600.0)
add(2, "Koto Mijoté", 62, "Koto", "Stutter", "1/16", mix=0.35, attack=2.0, decay=1800.0, sustain=0.0, release=700.0, space=0.35)
add(2, "Pétales de Koto", 67, "Koto", "Grain Delay", "1/8", mix=0.45, feedback=0.6, attack=2.0, release=900.0, space=0.45, brightness=0.6)
add(2, "Gamelan Frémissant", 64, "Gamelan", "Stutter", "1/8T", mix=0.3, attack=1.0, release=1500.0, space=0.4)
add(2, "Shamisen Haché", 60, "Shamisen", "Stutter", "1/16", mix=0.3, attack=1.0, release=500.0, space=0.25, brightness=0.6)
add(3, "Gouttes de Gamelan", 72, "Gamelan", "Répétitions", "1/8", mix=0.45, feedback=0.55, space=0.35, brightness=0.5)
add(3, "Bonang du Matin", 67, "Gamelan", "Répétitions", "1/8T", mix=0.4, feedback=0.5, space=0.4, brightness=0.3)
add(3, "Koto Goutte à Goutte", 76, "Koto", "Répétitions", "1/16", mix=0.45, feedback=0.6, space=0.35, brightness=0.7)
add(3, "Cloches du Temple", 60, "Gamelan", "Répétitions", "1/4", mix=0.5, feedback=0.65, space=0.6, damp=0.7, brightness=0.8)
add(4, "Nouilles de Bambou", 62, "Shakuhachi", "Étirement", "1/4", mix=0.5, stretch=0.6, attack=150.0, release=2500.0, space=0.5)
add(4, "Souffle Long", 67, "Shakuhachi", "Étirement", "1/2", mix=0.6, stretch=0.8, attack=200.0, release=3500.0, space=0.6, damp=0.6)
add(4, "Erhu Étiré", 64, "Erhu", "Étirement", "1/4", mix=0.55, stretch=0.7, attack=120.0, release=3000.0, space=0.5)
add(4, "Flûte de Brume", 69, "Shakuhachi", "Grain Delay", "1/8", mix=0.4, feedback=0.65, attack=180.0, release=2500.0, space=0.55)
add(5, "Bouillon de Koto", 62, "Koto", "Découpage", "1/16", arpOn=1, mix=0.45, attack=2.0, decay=900.0, sustain=0.0, release=300.0, space=0.3)
add(5, "Shamisen en Arpège", 64, "Shamisen", "Découpage", "1/16T", arpOn=1, arpOct=2, mix=0.4, attack=1.0, release=250.0, space=0.25)
add(5, "Oud du Souk", 57, "Oud", "Grain Delay", "1/8", arpOn=1, arpMode=1, mix=0.35, feedback=0.5, attack=2.0, release=400.0, space=0.3)
add(5, "Gamelan qui Tourne", 67, "Gamelan", "Découpage", "1/8T", arpOn=1, mix=0.4, attack=1.0, release=500.0, space=0.35)
add(6, "Fond de Taiko", 45, "Taiko", "Filtre modulé", "1/4", mix=0.45, attack=1.0, release=500.0, space=0.25, brightness=0.5)
add(6, "Grand Tambour", 40, "Taiko", "Répétitions", "1/4T", mix=0.35, feedback=0.4, attack=1.0, release=600.0, space=0.35, brightness=0.4)
add(6, "Oud Profond", 45, "Oud", "Filtre modulé", "1/2", mix=0.5, attack=2.0, release=700.0, space=0.2, brightness=0.35)
add(6, "Taiko et Bambou", 48, "Taiko", "Aucun", "1/4", mix=0.0, attack=1.0, release=500.0, space=0.3, brightness=0.6)

# ---------------------------------------------------------------------------------------------
# v0.3.0 : 8 recettes de plus par sachet (Soupe + Ramen) avec les sons de Ghislain (assets/samples)
root = pathlib.Path(__file__).resolve().parent.parent
SAMPLES = json.loads((root / "assets" / "samples" / "samples.json").read_text(encoding="utf-8"))
NAMES = {
 ("soupe", 1): ["Archet de Minuit", "Violon à l'Envers", "Crin Renversé", "Corde Retournée", "Valse Inversée", "Archet Fumé", "Violon du Marché", "Écho d'Archet"],
 ("soupe", 2): ["Harmonica Mijoté", "Souffle de Bouillon", "Harmonica Tiède", "Vapeur d'Harmonica", "Mijoté Bluesy", "Harmonica Fondant", "Bulle d'Harmonica", "Feu Doux"],
 ("soupe", 3): ["Verre de Sésame", "Goutte de Cristal", "Carillon de Verre", "Flûte-Cloche", "Flûte à Bec Perlée", "Goutte de Flûte", "Bulle Sifflée", "Flûtiau Sucré"],
 ("soupe", 4): ["Violon Infini", "Nouille de Soie", "Archet Tendu", "Corde Longue", "Violon Fil d'Or", "Nouille Mineure", "Long Soupir", "Fil de Violon"],
 ("soupe", 5): ["Flûte en Arpège", "Bouillon de Flûte", "Flûte qui Tourne", "Arpège Aérien", "Spirale de Flûte", "Flûte Pétillante", "Arpège Vapeur", "Tourbillon de Souffle"],
 ("soupe", 6): ["Violon des Profondeurs", "Fond de Violon", "Grave Mijoté", "Mandocelle Glissé", "Chœur de Flûtes", "Chœur du Fond", "Riff du Fond", "Archet de Cave"],
 ("ramen", 1): ["Erhu à Rebours", "Archet de Shanghai", "Soie Inversée", "Erhu Miroir", "Retour de Pékin", "Archet Lanterne", "Erhu de Nuit", "Corde de Thé"],
 ("ramen", 2): ["Koto Mijoté au Crin", "Pincée de Soie", "Corde Mijotée", "Archet de Kyoto", "Soie Tiède", "Koto du Soir", "Corde Gingembre", "Archet Miso"],
 ("ramen", 3): ["Gamelan de Flûte", "Gouttes de Bambou", "Pluie de Bali", "Gouttes Sifflées", "Riff de Rosée", "Flûte de Pluie", "Goutte d'Encens", "Rosée du Temple"],
 ("ramen", 4): ["Bambou Infini", "Nouille de Bambou", "Souffle de Bambou", "Brume Longue", "Bambou du Matin", "Souffle Ramen", "Flûte de Rizière", "Flûte Omni"],
 ("ramen", 5): ["Bouillon de Cordes", "Riff de Koto", "Violon au Gingembre", "Arpège de Soie", "Riff Pimenté", "Corde Sésame", "Bouillon Rapide", "Riff de Ramen"],
 ("ramen", 6): ["Fond de Bouillon", "Riff Polyphonique", "Vibrato du Fond", "Flûte Vibrée", "Riffs de Flûtes", "Fond Sifflé", "Fond de Riz", "Fond de Nuit"],
}
# effet du sachet (même logique que les recettes existantes) ; les divisions varient d'une recette à l'autre
STYLE = {1: ("Reverse", ["1/4", "1/2", "1/8", "1/4T"], dict(mix=0.65, space=0.35)),
         2: ("Stutter", ["1/16", "1/32", "1/8T", "1/16T"], dict(mix=0.35, space=0.35)),
         3: ("Répétitions", ["1/8", "1/8T", "1/16", "1/4"], dict(mix=0.45, feedback=0.5, space=0.3)),
         4: ("Étirement", ["1/4", "1/2", "1/4", "1/8"], dict(mix=0.5, stretch=0.6, space=0.45)),
         5: ("Découpage", ["1/16", "1/16T", "1/8T", "1/8"], dict(mix=0.4, space=0.3, arpOn=1)),
         6: ("Filtre modulé", ["1/4", "1/2", "1/4T", "1/8"], dict(mix=0.45, space=0.25))}
for (mode, sachet), names in NAMES.items():
    MODE = mode
    fx, divs, base = STYLE[sachet]
    pool = [m for m in SAMPLES if m["mode"] == mode and m["sachet"] == sachet]
    assert len(pool) == 8
    for j, (m, nm) in enumerate(zip(pool, names)):
        kw = dict(base)
        kw.update(attack=5.0, decay=1200.0, sustain=1.0, release=500.0 + 150.0 * (j % 4), brightness=0.75 - 0.05 * (j % 3), sample=m["id"])
        if j % 2 and sachet != 5: kw["arpMode"] = 1
        if sachet == 5 and j % 3 == 2: kw["arpOct"] = 2
        if sachet == 5 and mode == "ramen": kw["arpOn"] = 0     # riffs de violon : l'arpège relancerait sans cesse leur début très doux
        add(sachet, nm, m["root"], "Sons de Ghislain", fx, divs[j % 4], **kw)
MODE = "soupe"

assert len(presets) == 150, len(presets)
assert len({p["name"] for p in presets}) == 150

lv = root / "presets" / "levels.json"
if lv.exists():
    levels = json.loads(lv.read_text(encoding="utf-8"))
    for p in presets:
        if p["name"] in levels: p["params"]["level"] = levels[p["name"]]
(root / "presets").mkdir(exist_ok=True)
(root / "presets" / "factory.json").write_text(json.dumps(
    {"version": 2, "sachets": [{"n": n, "name": s, "icon": i} for n, s, i in SACHETS],
     "ramenSachets": [{"n": n, "name": s, "icon": i} for n, s, i in RAMEN_SACHETS], "instruments": INST, "fx": FX,
     "divisions": DIV, "presets": presets}, ensure_ascii=False, indent=1), encoding="utf-8")
ORDER = ["inst", "fx", "division", "reverseOn", "stutterOn", "mix", "feedback", "stretch", "tone", "damp", "space", "level",
         "attack", "decay", "sustain", "release", "brightness", "tune", "arpOn", "arpMode", "arpOct", "sample"]
lines = ["// Généré par tools/generate_factory_presets.py", "// nom, note, " + ", ".join(ORDER)]
for p in presets:
    lines.append('{ "%s", %d, { %s } },' % (p["name"].replace('"', ""), p["root"], ", ".join("%.4ff" % float(p["params"][k]) for k in ORDER)))
(root / "tests").mkdir(exist_ok=True)
(root / "tests" / "factory_presets.inc").write_text("\n".join(lines) + "\n", encoding="utf-8")
# liste des sons pour le plugin (choix du paramètre « sample ») et les tests
(root / "source" / "SampleList.h").write_text("// Généré par tools/generate_factory_presets.py (sons de Ghislain, assets/samples)\n#pragma once\nnamespace soup\n{\n"
    + "inline constexpr int kNumSamples = %d;\n" % len(SAMPLES)
    + "inline const char* const kSampleFiles[] = { " + ", ".join('"%s"' % m["file"] for m in SAMPLES) + " };\n"
    + "inline const int kSampleRoots[] = { " + ", ".join(str(m["root"]) for m in SAMPLES) + " };\n}\n", encoding="utf-8")
print(len(presets), "presets")
