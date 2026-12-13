"""Presets d'usine de LA BICRAVE → source/engine/Presets.h
Familles (= skins) : Weed / Hangar, Pills / Sous le pont, Crack / Parking souterrain, Hashish / Garage Lowrider, Cocaïne / Port de nuit.
Le niveau (level, dB) de chaque preset est calibré par tests/EngineTest --calibrate puis écrit dans tools/levels.json."""
import json, os, pathlib

ROOT = pathlib.Path(__file__).resolve().parent.parent
LEVELS = json.loads((ROOT / "tools/levels.json").read_text()) if (ROOT / "tools/levels.json").exists() else {}

# oscillateurs : saw, sinus, triangle, pulse, onde modulée → [niveau, octave, détune cents, pan]
def P(fam, cat, name, osc=None, pluck=0, breath=0, adsr=(0.005, 0.3, 0.8, 0.3), cut=12000, reso=0.1, env=0, drive=0,
      arp=None, delay=None, reverb=None, stutter=None):
    o = [[0, 0, 0, 0] for _ in range(5)]
    for i, v in (osc or {}).items(): o[i] = list(v) + [0] * (4 - len(v))
    # Réglage 12/2026 : sons plus courts, moins aigus, effets plus discrets (retour de Ghislain)
    for v in o:
        if v[1] >= 2: v[0] *= .35
        elif v[1] >= 1: v[0] *= .5
    at, dc, su, rl = adsr
    rl = min(rl, 1.6 if cat in ("Pad", "Nappe", "Texture") else 1.0)
    if su <= .05: dc = min(dc, 1.8)
    adsr = (at, dc, su, rl); cut = min(cut, 5000); reso = min(reso, .45)
    if delay: delay = (delay[0], min(delay[1], .38), min(delay[2], .18))
    if reverb: reverb = (min(reverb[0], .55), min(reverb[1], .35))
    if arp: pass
    return dict(fam=fam, cat=cat, name=name, osc=o, pluck=pluck, breath=breath, adsr=adsr, cut=cut, reso=reso, env=env, drive=drive,
                arp=arp, delay=delay, reverb=reverb, stutter=stutter)

SAW, SIN, TRI, PUL, MOD = range(5)
W, PI, CR, HA, CO = "Weed", "Pills", "Crack", "Hashish", "Cocaïne"
presets = [
    # ---------------- WEED · Hangar : pads aériens, nappes, synthés planants, arpèges doux, longue réverbe
    P(W, "Pad", "Sativa", {SAW: (.5, 0, -9, -.6), 4: (.5, 0, 9, .6), TRI: (.4, -1)}, adsr=(1.2, 2, .8, 2.5), cut=2600, reso=.15, env=.2, delay=(2, .3, .18), reverb=(.75, .55)),
    P(W, "Pad", "Amnesia", {SAW: (.45, 0, -14, -.7), SAW + 1: (0, 0), MOD: (.55, 0, 12, .7), SIN: (.4, -1)}, adsr=(1.8, 3, .7, 3.5), cut=1800, reso=.25, env=.15, reverb=(.85, .65)),
    P(W, "Pad", "Cali Kush", {TRI: (.6, 0, -6, -.5), PUL: (.3, 0, 7, .5), SIN: (.4, 1)}, adsr=(.9, 1.5, .85, 2.2), cut=3400, reso=.1, env=.1, delay=(1, .35, .2), reverb=(.7, .5)),
    P(W, "Pad", "Hangar Pad 01", {SAW: (.5, 0, -8, -.5), SAW + 3: (.35, 0, 8, .5), SIN: (.35, -1)}, adsr=(.7, 1.2, .8, 1.8), cut=2200, reso=.2, env=.25, reverb=(.65, .5)),
    P(W, "Nappe", "Brume d'Ambre", {MOD: (.6, 0, -10, -.6), TRI: (.5, 1, 10, .6)}, adsr=(2.5, 3, .9, 4), cut=1500, reso=.3, env=.1, reverb=(.9, .7)),
    P(W, "Nappe", "Fumée Lente", {SIN: (.6, 0, 0, 0), TRI: (.4, 1, 6, .4), MOD: (.3, -1, -6, -.4)}, adsr=(1.5, 2, .8, 3), cut=4000, reso=.05, reverb=(.8, .6)),
    P(W, "Planant", "Haze Lead", {SAW: (.6, 0, -5, -.2), PUL: (.3, 0, 5, .2)}, adsr=(.08, .6, .7, .9), cut=3200, reso=.3, env=.35, delay=(2, .4, .25), reverb=(.6, .45)),
    P(W, "Planant", "Plafond Haut", {TRI: (.6, 1, 0, 0), SIN: (.5, 0)}, adsr=(.4, 1, .75, 1.6), cut=5000, reso=.1, env=.1, delay=(0, .45, .25), reverb=(.75, .6)),
    P(W, "Arpège", "Bourgeon Arp", {TRI: (.6, 0, 0, -.3), SIN: (.4, 1, 0, .3)}, adsr=(.005, .35, .3, .5), cut=3600, reso=.2, env=.3, arp=(3, 0, 2), delay=(2, .35, .2), reverb=(.6, .45)),
    P(W, "Arpège", "Ganja Drops", {PUL: (.45, 0, 0, -.2), SIN: (.5, 0, 0, .2)}, pluck=.3, adsr=(.005, .4, .2, .6), cut=2800, reso=.25, env=.4, arp=(3, 2, 2), delay=(1, .4, .22), reverb=(.55, .4)),
    P(W, "Arpège", "Nuage Lent", {SIN: (.6, 0), TRI: (.4, 1)}, adsr=(.02, .6, .4, 1.2), cut=4500, reso=.1, env=.2, arp=(1, 2, 2), delay=(2, .4, .25), reverb=(.8, .6)),
    P(W, "Pad", "Sous Serre", {SAW: (.4, 0, -12, -.8), SAW + 4: (.4, 0, 12, .8), TRI: (.4, 0)}, adsr=(1, 2, .75, 2.8), cut=1200, reso=.35, env=.3, reverb=(.8, .6)),

    # ---------------- PILLS · Sous le pont : saws simples / épaisses, supersaws, saw + sinus/triangle, leads saturés, plucks, arpèges de plucks
    P(PI, "Saw", "Saw Bleue", {SAW: (.8, 0)}, adsr=(.005, .3, .8, .25), cut=6000, reso=.15, env=.2),
    P(PI, "Saw", "Saw Épaisse", {SAW: (.55, 0, -12, -.7), MOD: (.55, 0, 12, .7), SIN: (.4, -1)}, adsr=(.005, .4, .85, .3), cut=5200, reso=.1, env=.2, drive=.15),
    P(PI, "Supersaw", "Supersaw Rave", {SAW: (.5, 0, -18, -.9), MOD: (.5, 0, 18, .9), PUL: (.3, 0, -7, -.3), TRI: (.3, 1, 7, .3)}, adsr=(.01, .5, .85, .45), cut=7000, reso=.1, env=.15, reverb=(.5, .35)),
    P(PI, "Supersaw", "Néon Magenta", {SAW: (.5, 0, -22, -1), MOD: (.5, 0, 22, 1), SIN: (.35, -1)}, adsr=(.01, .4, .8, .6), cut=4800, reso=.2, env=.3, delay=(2, .3, .18), reverb=(.55, .35)),
    P(PI, "Saw + Sinus", "Saw Sinus", {SAW: (.55, 0), SIN: (.55, -1)}, adsr=(.005, .3, .85, .3), cut=4200, reso=.15, env=.2),
    P(PI, "Saw + Triangle", "Saw Triangle", {SAW: (.5, 0, -4), TRI: (.55, 1, 4)}, adsr=(.005, .35, .8, .3), cut=5000, reso=.1, env=.25),
    P(PI, "Lead", "Pilule Rose", {SAW: (.6, 0, -6, -.2), PUL: (.4, 0, 6, .2)}, adsr=(.005, .3, .75, .25), cut=3800, reso=.35, env=.4, drive=.35, delay=(3, .3, .15)),
    P(PI, "Lead", "Lead Pont", {SAW: (.7, 0), SIN: (.3, -1)}, adsr=(.01, .25, .8, .2), cut=4500, reso=.3, env=.35, drive=.3, delay=(2, .35, .2), reverb=(.4, .25)),
    P(PI, "Pluck", "Pluck Bleu", {SAW: (.5, 0), TRI: (.3, 1)}, pluck=.2, adsr=(.002, .25, .0, .25), cut=2400, reso=.3, env=.7, reverb=(.45, .3)),
    P(PI, "Pluck", "Gélule", {PUL: (.5, 0), SIN: (.4, 0)}, adsr=(.002, .2, .0, .2), cut=2000, reso=.35, env=.8, delay=(3, .3, .2)),
    P(PI, "Arpège", "Arp Comprimé", {SAW: (.5, 0), TRI: (.3, 1)}, adsr=(.002, .2, .0, .2), cut=2600, reso=.35, env=.75, arp=(3, 0, 2), delay=(2, .3, .2), reverb=(.4, .3)),
    P(PI, "Arpège", "Arp Néon", {PUL: (.5, 0, 0, -.3), SAW: (.4, 0, 7, .3)}, adsr=(.002, .18, .0, .18), cut=3000, reso=.3, env=.8, arp=(3, 2, 3), delay=(1, .35, .2), reverb=(.45, .3)),

    # ---------------- CRACK / OPIACÉS · Parking souterrain : textures modulées, sons qui se déforment, stutter, échos, séquences arpégées
    P(CR, "Texture", "Crack", {MOD: (.6, 0, -8, -.5), PUL: (.4, 0, 8, .5)}, adsr=(.01, .5, .7, .5), cut=2600, reso=.5, env=.5, drive=.3, stutter=(1, 3, .6), delay=(4, .35, .2)),
    P(CR, "Texture", "Héroïne", {MOD: (.55, -1, -15, -.7), SIN: (.5, 0), TRI: (.3, 1, 15, .7)}, adsr=(1.5, 3, .7, 3.5), cut=1600, reso=.45, env=.2, delay=(1, .55, .3), reverb=(.75, .55)),
    P(CR, "Texture", "Fentanyl", {MOD: (.6, 0, -25, -1), MOD - 1: (.4, 0, 25, 1)}, adsr=(.6, 2, .6, 2.5), cut=1100, reso=.6, env=.35, drive=.2, delay=(2, .6, .3), reverb=(.7, .5)),
    P(CR, "Déformé", "Parking -2", {SAW: (.5, 0, -30, -.6), MOD: (.5, 0, 30, .6)}, adsr=(.05, 1, .6, 1.2), cut=2000, reso=.55, env=.4, drive=.25, delay=(1, .45, .25)),
    P(CR, "Déformé", "Néon Cassé", {PUL: (.6, 0), MOD: (.4, 1, -9)}, adsr=(.005, .4, .5, .4), cut=3000, reso=.6, env=.6, drive=.4, stutter=(1, 4, .5)),
    P(CR, "Stutter", "Bégaiement", {SAW: (.5, 0), SIN: (.4, -1)}, adsr=(.005, .3, .7, .3), cut=3500, reso=.3, env=.4, stutter=(1, 3, 1.0)),
    P(CR, "Stutter", "Coupure Nette", {PUL: (.6, 0), TRI: (.4, 1)}, adsr=(.002, .2, .6, .2), cut=4200, reso=.25, env=.5, stutter=(1, 5, .8), delay=(5, .3, .15)),
    P(CR, "Écho", "Écho Béton", {TRI: (.6, 0), SIN: (.4, 1)}, pluck=.3, adsr=(.002, .35, .1, .4), cut=3200, reso=.3, env=.5, delay=(1, .6, .35), reverb=(.55, .4)),
    P(CR, "Écho", "Échos de Pilier", {SAW: (.5, 0)}, adsr=(.005, .25, .2, .3), cut=2200, reso=.4, env=.6, delay=(3, .65, .35)),
    P(CR, "Séquence", "Séquence Sombre", {SAW: (.55, -1), PUL: (.4, 0)}, adsr=(.002, .2, .1, .2), cut=1800, reso=.5, env=.8, drive=.2, arp=(3, 0, 1), delay=(2, .4, .2)),
    P(CR, "Séquence", "Manque", {MOD: (.6, 0), SIN: (.4, -1)}, adsr=(.002, .25, .0, .25), cut=2200, reso=.55, env=.8, arp=(4, 3, 2), delay=(1, .45, .25), reverb=(.45, .3)),
    P(CR, "Séquence", "Descente", {TRI: (.6, 0), PUL: (.35, 1)}, adsr=(.002, .2, .0, .2), cut=3000, reso=.35, env=.7, arp=(3, 1, 3), delay=(2, .4, .2), reverb=(.5, .35)),

    # ---------------- HASHISH · Garage Lowrider : contrebasse, saxos, cuivres, cordes, violon, flûte de Pan, flûte orientale, sitar + « air bouca »
    P(HA, "Basse", "Trois Fois Filtré", {SIN: (.6, -1), TRI: (.35, 0)}, pluck=.55, adsr=(.004, 1.2, .2, .4), cut=900, reso=.1, env=.3, drive=.1),
    P(HA, "Basse", "Contrebasse", {SIN: (.5, -1), TRI: (.3, 0)}, pluck=.6, adsr=(.006, 1.5, .1, .35), cut=750, reso=.05, env=.35),
    P(HA, "Sax", "Afghan Sax", {SAW: (.5, 0), PUL: (.3, 0, 4)}, breath=.4, adsr=(.04, .4, .8, .25), cut=1900, reso=.35, env=.25, drive=.25, reverb=(.4, .3)),
    P(HA, "Sax", "Sax Lowrider", {SAW: (.55, 0), TRI: (.3, 0)}, breath=.35, adsr=(.05, .3, .85, .3), cut=2400, reso=.3, env=.2, drive=.3, reverb=(.45, .3)),
    P(HA, "Cuivres", "Section Ketama", {SAW: (.5, 0, -8, -.6), SAW + 4: (.5, 0, 8, .6), PUL: (.3, -1)}, breath=.15, adsr=(.06, .5, .85, .35), cut=2200, reso=.15, env=.45, reverb=(.45, .3)),
    P(HA, "Cordes", "Cordes Chromées", {SAW: (.45, 0, -10, -.8), MOD: (.45, 0, 10, .8), TRI: (.3, 1)}, adsr=(.35, 1, .85, 1.2), cut=3500, reso=.1, env=.1, reverb=(.6, .45)),
    P(HA, "Cordes", "Violon Bordeaux", {SAW: (.6, 0, 0)}, breath=.08, adsr=(.15, .6, .85, .6), cut=4200, reso=.2, env=.15, reverb=(.55, .4)),
    P(HA, "Flûte", "Flûte de Pan", {SIN: (.55, 0), TRI: (.2, 1)}, breath=.55, adsr=(.06, .3, .85, .3), cut=3800, reso=.1, env=.1, reverb=(.6, .45)),
    P(HA, "Flûte", "Flûte Orientale", {SIN: (.5, 0), TRI: (.3, 0, 6)}, breath=.65, adsr=(.08, .4, .8, .4), cut=3000, reso=.2, env=.1, delay=(2, .3, .15), reverb=(.55, .45)),
    P(HA, "Sitar", "Sitar Ketama", {SAW: (.25, 0), PUL: (.2, 1)}, pluck=.75, adsr=(.002, 2.5, .0, .6), cut=5000, reso=.4, env=.2, drive=.15, reverb=(.45, .35)),
    P(HA, "Percussions", "Air Bouca 1", {SIN: (.6, -1)}, pluck=.4, breath=.6, adsr=(.001, .08, .0, .06), cut=2500, reso=.2, env=.9),
    P(HA, "Percussions", "Air Bouca 2", {TRI: (.5, 0)}, breath=.8, adsr=(.001, .05, .0, .05), cut=4000, reso=.3, env=.8),

    # ---------------- COCAÏNE · Port de nuit : leads, pianos, guitares très réverbérés ; vibraphone, kalimba, xylophone hybrides
    P(CO, "Lead", "Port de Nuit", {SAW: (.5, 0, -5, -.3), SIN: (.4, 1, 5, .3)}, adsr=(.02, .5, .7, .9), cut=4200, reso=.25, env=.3, delay=(2, .4, .22), reverb=(.85, .6)),
    P(CO, "Lead", "Ligne Blanche", {PUL: (.5, 0), TRI: (.4, 1)}, adsr=(.01, .4, .7, .8), cut=5200, reso=.2, env=.35, delay=(1, .45, .25), reverb=(.8, .55)),
    P(CO, "Piano", "Piano Conteneur", {TRI: (.45, 0), SIN: (.4, 1)}, pluck=.5, adsr=(.002, 2.5, .0, .8), cut=4800, reso=.05, env=.4, reverb=(.85, .6)),
    P(CO, "Piano", "Piano Grue", {SIN: (.5, 0), TRI: (.3, 1, 3)}, pluck=.45, adsr=(.002, 3, .0, 1), cut=3800, reso=.05, env=.35, delay=(1, .3, .15), reverb=(.9, .65)),
    P(CO, "Guitare", "Guitare Quai", {SAW: (.2, 0)}, pluck=.8, adsr=(.002, 2, .0, .7), cut=4400, reso=.15, env=.3, delay=(2, .35, .2), reverb=(.85, .6)),
    P(CO, "Guitare", "Guitare Cyan", {TRI: (.2, 0)}, pluck=.85, adsr=(.002, 1.6, .0, .6), cut=6000, reso=.2, env=.25, delay=(1, .4, .25), reverb=(.9, .65)),
    P(CO, "Vibraphone", "Vibra Bleu Nuit", {SIN: (.6, 0), SIN + 1: (0, 0), TRI: (.2, 2)}, pluck=.2, adsr=(.002, 2.8, .0, 1.2), cut=7000, reso=.05, env=.1, delay=(2, .3, .18), reverb=(.85, .6)),
    P(CO, "Kalimba", "Kalimba Quai", {SIN: (.5, 0), TRI: (.25, 2)}, pluck=.4, adsr=(.001, 1.2, .0, .7), cut=6000, reso=.1, env=.2, reverb=(.8, .55)),
    P(CO, "Xylophone", "Xylo Néon", {TRI: (.5, 0), SIN: (.4, 2)}, pluck=.35, adsr=(.001, .5, .0, .4), cut=7500, reso=.1, env=.2, delay=(3, .3, .15), reverb=(.75, .5)),
    P(CO, "Lead", "Poudre Fine", {SIN: (.6, 0), MOD: (.3, 1, 7)}, adsr=(.03, .6, .75, 1.1), cut=4800, reso=.2, env=.2, delay=(2, .45, .25), reverb=(.9, .7)),
    P(CO, "Piano", "Rhodes Cargo", {SIN: (.6, 0), TRI: (.3, 1)}, pluck=.3, adsr=(.002, 2, .1, .9), cut=3000, reso=.1, env=.3, delay=(2, .3, .15), reverb=(.8, .55)),
    P(CO, "Kalimba", "Kalimba Conteneur", {SIN: (.55, 0), SIN + 1: (0, 0), PUL: (.15, 1)}, pluck=.45, adsr=(.001, 1, .0, .6), cut=5200, reso=.15, env=.25, delay=(1, .35, .2), reverb=(.85, .6)),
]

def cpp_str(s): return '"' + s.replace('"', '\\"') + '"'
out = ["#pragma once", "// LA BICRAVE — presets d'usine (généré par tools/generate_presets.py, ne pas modifier à la main)", '#include "BicraveEngine.h"', "namespace bc", "{",
       "struct PresetDef { const char* family; const char* category; const char* name; float o[5][4]; float pluck, breath, a, d, s, r, cut, reso, env, drive; int arpRate, arpMode, arpOct; int dlyDiv; float dlyFb, dlyMix; float rvSize, rvMix; int stOn, stDiv; float stMix; float level; };",
       "inline constexpr const char* kFamilies[5] = { \"Weed\", \"Hashish\", \"Pills\", \"Crack\", \"Cocaïne\" };   // même ordre que les onglets de l'interface",
       "inline constexpr PresetDef kPresets[] = {"]
for p in presets:
    a = p["arp"] or (-1, 0, 1); d = p["delay"] or (-1, .3, 0); rv = p["reverb"] or (-1, 0); st = p["stutter"] or (0, 3, 0)
    o = ", ".join("{ %g, %g, %g, %g }" % tuple(x) for x in p["osc"])
    lvl = LEVELS.get(p["name"], 0.0)
    F = lambda v: ("%.6g" % v) + ("" if "." in ("%.6g" % v) or "e" in ("%.6g" % v) else ".") + "f"
    out.append("    { %s, %s, %s, { %s }, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %d, %d, %d, %d, %s, %s, %s, %s, %d, %d, %s, %s }," % (
        cpp_str(p["fam"]), cpp_str(p["cat"]), cpp_str(p["name"]), o, *map(F, [p["pluck"], p["breath"], *p["adsr"], p["cut"], p["reso"], p["env"], p["drive"]]),
        a[0], a[1], a[2], d[0], F(d[1]), F(d[2]), F(rv[0]), F(rv[1]), st[0], st[1], F(st[2]), F(lvl)))
    out[-1] = out[-1]
out += ["};", r"""
// coins du carré PIÈCE pour une taille donnée (carré centré)
inline void cornersForSize (float size, float x[4], float y[4])
{ const float h = 0.12f + 0.3f * size; x[0] = 0.5f - h; y[0] = 0.5f - h; x[1] = 0.5f + h; y[1] = 0.5f - h; x[2] = 0.5f + h; y[2] = 0.5f + h; x[3] = 0.5f - h; y[3] = 0.5f + h; }

inline Params toParams (const PresetDef& d)
{
    Params p;
    for (int i = 0; i < 5; ++i) { p.osc[i].level = d.o[i][0]; p.osc[i].oct = d.o[i][1]; p.osc[i].detune = d.o[i][2]; p.osc[i].pan = d.o[i][3]; }
    p.pluck = d.pluck; p.breath = d.breath; p.attack = d.a; p.decay = d.d; p.sustain = d.s; p.release = d.r;
    p.cutoff = d.cut; p.reso = d.reso; p.envAmt = d.env; p.drive = d.drive; p.level = d.level;
    p.arpOn = d.arpRate >= 0; p.arpRate = d.arpRate < 0 ? 3 : d.arpRate; p.arpMode = d.arpMode; p.arpOct = d.arpOct;
    p.semiOn = d.dlyDiv >= 0; p.semiDiv = d.dlyDiv < 0 ? 2 : d.dlyDiv; p.semiFb = d.dlyFb; p.semiMix = d.dlyMix;
    p.pieceOn = d.rvSize >= 0; p.pieceMix = d.rvMix;
    float x[4], y[4]; cornersForSize (d.rvSize < 0 ? 0.5f : d.rvSize, x, y); const auto g = geometryFromCorners (x, y);
    p.size = g.size; p.decaySec = g.decaySec; p.diffusion = g.diffusion; p.damping = g.damping;
    p.detOn = d.stOn != 0; p.detMode = 1; p.detDiv = d.stDiv; p.detMix = d.stMix;
    return p;
}
""", "inline constexpr int kNumPresets = (int) (sizeof (kPresets) / sizeof (kPresets[0]));", "", "inline int familyIndex (const char* f)",
        "{ for (int i = 0; i < 5; ++i) { const char* a = kFamilies[i]; const char* b = f; while (*a && *a == *b) { ++a; ++b; } if (! *a && ! *b) return i; } return 0; }", "} // namespace bc", ""]
(ROOT / "source/engine/Presets.h").write_text("\n".join(out))
names = [p["name"] for p in presets]; assert len(names) == len(set(names)), "noms en double"
print(len(presets), "presets")
