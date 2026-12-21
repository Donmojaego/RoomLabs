# Burger Tronic — génère source/engine/Presets.h (presets d'usine, paramétriques : aucun sample).
# Les niveaux viennent de tools/levels.json (calibrés par BurgerEngineTest --calibrate).
import json, os
HERE = os.path.dirname(os.path.abspath(__file__))
levels = {}
lp = os.path.join(HERE, 'levels.json')
if os.path.exists(lp): levels = json.load(open(lp, encoding='utf-8'))

VA, WT, FM = 0, 1, 2
SIN, TRI, SAW, PUL = 0, 1, 2, 3
def L(eng=VA, wave=SAW, shape=.5, tune=0, det=8, cut=12000, res=.1, a=.005, d=.3, s=.8, r=.3, lvl=.7, pan=0, on=1):
    return [on, eng, wave, shape, tune, det, cut, res, a, d, s, r, lvl, pan]
OFF = L(on=0, lvl=0)
BASE = dict(bun=0, meat=0, stutter=1, sc=.6, ftype=0, tone=0, res=0, env=0, bite=0, juice=0, lfoRate=2, lfoSync=0, lfoDiv=2, lfoDest=1, mix=.5,
            chorus=0, reverb=.15, rvSize=.5, tomato=0, delay=.25, delayDiv=2, delayFb=.35, salad=0, width=1.4, fried=0, vinyl=.3, raw=0, hiss=.3, glide=0, velo=.7)
P = []
def add(cat, name, layers, **kw):
    d = dict(BASE); d.update(kw); layers = (layers + [OFF] * 4)[:4]
    # 0.1.2 : accordé sur Do — couches à l'octave seulement (quinte → octave), désaccord des 2 oscillateurs limité à ±10 cents
    for ly in layers:
        if ly[4] % 12: ly[4] = 12 * round(ly[4] / 12) or 12
        ly[5] = max(-10, min(10, ly[5]))
    if name == 'Log Drum Grillé': layers[0][3] = .4
    P.append((cat, name, layers, d))

# ---------------- Leads
add('Leads', 'Beef Lead', [L(VA, SAW, .2, 0, 12, 5200, .25, .005, .3, .8, .25), L(VA, PUL, .3, 0, 6, 4200, .2, .005, .3, .8, .25, .5), L(VA, SIN, 0, -12, 0, 2000, 0, .005, .4, .9, .3, .45)], bite=.25, chorus=.2, tomato=1, delay=.18, juice=.15, lfoDest=0)
add('Leads', 'Cheddar Solo', [L(VA, SAW, 0, 0, 18, 6000, .3), L(WT, 5, .4, 12, 8, 7000, .1, lvl=.35)], glide=.06, chorus=.25, tomato=1, delay=.2, delayDiv=1, juice=.1, lfoDest=0)
add('Leads', 'Moutarde Forte', [L(VA, PUL, .6, 0, 10, 3800, .45), L(VA, SAW, .2, 7, 10, 3800, .4, lvl=.4)], bite=.5, tone=.3, tomato=1, delay=.2)
add('Leads', 'Néon Grill', [L(WT, 2, .6, 0, 14, 8000, .2), L(VA, SAW, 0, 12, 20, 9000, .1, lvl=.35), L(FM, 1, .25, 0, 0, 9000, 0, .005, .2, .4, .3, .3)], chorus=.3, reverb=.25, tomato=1, delay=.22)
add('Leads', 'Sifflet Sésame', [L(VA, SIN, .3, 12, 4, 12000, 0, .02, .3, .9, .3)], glide=.08, juice=.25, lfoDest=0, lfoRate=5.5, reverb=.3, tomato=1, delay=.25)
add('Leads', 'Smash Lead', [L(VA, SAW, .3, 0, 25, 4500, .3), L(VA, SAW, .3, 0, -25, 4500, .3, pan=.3), L(VA, PUL, .2, -12, 0, 2500, .1, lvl=.5)], bite=.4, salad=1, width=1.5, tomato=1, delay=.15)
add('Leads', 'Fumée Lead', [L(WT, 0, .5, 0, 10, 4000, .25, .03, .5, .7, .4)], juice=.2, lfoDest=1, lfoRate=.8, reverb=.35, chorus=.2, raw=1, hiss=.25)
add('Leads', 'Double Steak', [L(VA, SAW, .4, 0, 15, 5000, .2), L(FM, 0, .45, 0, 0, 7000, 0, lvl=.45)], meat=0, bite=.3, chorus=.15, tomato=1, delay=.2)
# ---------------- Bass
add('Bass', 'Steak Sub', [L(VA, SIN, .1, -12, 0, 800, 0, .003, .4, .9, .15), L(VA, SAW, .1, -12, 6, 900, .2, lvl=.3)], ftype=1, velo=.4, reverb=0)
add('Bass', 'Basse Brioche', [L(VA, SAW, .4, -12, 8, 1200, .35, .003, .25, .6, .15), L(VA, SIN, 0, -24, 0, 400, 0, lvl=.6)], bun=1, sc=.4, ftype=1, env=.3, reverb=0)
add('Bass', 'Reese Bacon', [L(VA, SAW, 0, -12, 30, 1800, .2), L(VA, SAW, 0, -12, -30, 1800, .2, pan=.2), L(VA, SIN, 0, -24, 0, 300, 0, lvl=.55)], ftype=1, juice=.15, lfoDest=1, lfoRate=.3, bite=.2, reverb=0)
add('Bass', 'Pickles Pluck Bass', [L(VA, PUL, .2, -12, 4, 1500, .3, .002, .25, .2, .12)], env=.45, ftype=1, reverb=0)
add('Bass', 'FM Bass Grill', [L(FM, 3, .5, -12, 0, 3000, 0, .002, .35, .5, .15), L(VA, SIN, 0, -12, 0, 600, 0, lvl=.5)], reverb=0, bite=.15)
add('Bass', 'Ketchup Wobble', [L(VA, SAW, .3, -12, 12, 900, .45)], ftype=1, juice=.7, lfoSync=1, lfoDiv=3, lfoDest=1, bite=.35, reverb=0)
add('Bass', 'Pain Noir', [L(WT, 6, .6, -12, 6, 1400, .1), L(VA, SIN, 0, -24, 0, 300, 0, lvl=.55)], ftype=1, reverb=0)
add('Bass', 'Acid Mayo', [L(VA, SAW, 0, -12, 0, 700, .75, .002, .2, .3, .1)], ftype=1, env=.55, bite=.45, tomato=1, delay=.15, delayDiv=1, reverb=0)
# ---------------- Keys
add('Keys', 'Rhodes Toasté', [L(FM, 0, .25, 0, 4, 6000, 0, .003, 1.2, .3, .5), L(VA, SIN, 0, 12, 0, 9000, 0, .003, .6, .1, .4, .2)], chorus=.35, reverb=.25, juice=.12, lfoDest=2, lfoRate=4.5)
add('Keys', 'Orgue Diner', [L(WT, 1, .3, 0, 3, 9000, 0, .004, .1, 1, .08)], chorus=.4, juice=.12, lfoDest=0, lfoRate=6, reverb=.2)
add('Keys', 'Piano Sésame', [L(FM, 1, .2, 0, 2, 7000, 0, .002, 1.6, .15, .6), L(VA, TRI, 0, 0, 3, 5000, 0, .002, 1.2, .1, .5, .4)], reverb=.3, velo=.85)
add('Keys', 'Wurli Cheddar', [L(VA, PUL, .4, 0, 3, 3200, .15, .003, .9, .4, .3), L(FM, 0, .3, 12, 0, 6000, 0, .002, .5, .1, .3, .3)], bite=.2, chorus=.2, reverb=.2, juice=.15, lfoDest=2, lfoRate=5)
add('Keys', 'Clavinet Frites', [L(VA, PUL, .7, 0, 0, 4200, .35, .002, .3, .4, .1)], env=.3, bite=.25, reverb=.1)
add('Keys', 'EP Nuit', [L(FM, 0, .35, 0, 5, 5000, 0, .004, 1.5, .35, .8), L(WT, 0, .3, 0, 6, 3000, .1, .05, 1, .5, .8, .3)], chorus=.4, reverb=.45, rvSize=.7)
add('Keys', 'Orgue Gospel', [L(WT, 1, .8, 0, 4, 9000, 0, .004, .1, 1, .1), L(VA, SIN, 0, -12, 0, 2000, 0, .004, .1, 1, .1, .4)], chorus=.35, juice=.2, lfoDest=0, lfoRate=6.5, reverb=.25, bite=.15)
add('Keys', 'Cloches Comptoir', [L(WT, 3, .4, 0, 2, 9000, 0, .002, 1.8, .1, 1.2)], reverb=.4, tomato=1, delay=.2)
# ---------------- Pads
add('Pads', 'Pad Brioche', [L(VA, SAW, .2, 0, 14, 2400, .1, .6, 1, .8, 1.2), L(WT, 0, .5, 0, 10, 3000, .1, .8, 1, .8, 1.4)], bun=1, sc=.2, chorus=.35, reverb=.5, rvSize=.75)
add('Pads', 'Nuage Sésame', [L(WT, 5, .3, 0, 16, 5000, .05, 1, 1, .85, 1.8), L(WT, 0, .7, 12, 12, 4000, .1, 1.2, 1, .8, 2, .35), L(VA, SIN, 0, -12, 0, 1500, 0, 1, 1, .9, 1.8, .4)], chorus=.4, reverb=.55, rvSize=.8, salad=1, width=1.6)
add('Pads', 'Couches Chaudes', [L(VA, SAW, 0, 0, 20, 1800, .15, .7, 1, .8, 1.4), L(VA, SAW, 0, 0, -20, 1800, .15, .7, 1, .8, 1.4, pan=.3), L(VA, PUL, .5, 12, 8, 2500, .1, 1, 1, .7, 1.6, .3, -.3), L(VA, SIN, 0, -12, 0, 900, 0, .7, 1, .9, 1.4, .4)], chorus=.3, reverb=.45, juice=.15, lfoRate=.25)
add('Pads', 'Voyelles Tièdes', [L(WT, 0, .2, 0, 10, 3500, .15, .8, 1, .85, 1.5)], juice=.35, lfoDest=1, lfoRate=.15, reverb=.5, chorus=.25)
add('Pads', 'Vapeur Grill', [L(WT, 4, .5, 0, 12, 2500, .2, 1.2, 1, .8, 2), L(VA, TRI, 0, 12, 6, 4000, 0, 1.5, 1, .7, 2, .3)], reverb=.6, rvSize=.85, raw=1, hiss=.3)
add('Pads', 'Pad Veggie', [L(VA, SAW, .1, 0, 12, 2000, .1, .5, 1, .8, 1.2), L(WT, 1, .5, 0, 6, 4000, 0, .5, 1, .8, 1.2, .5), L(WT, 5, .5, 0, 14, 5000, .05, .3, 1, .8, 1.2, .5), L(VA, SIN, 0, -12, 0, 800, 0, .3, 1, .9, 1.2, .4)], meat=2, sc=.7, chorus=.3, reverb=.4)
add('Pads', 'Aube Ketchup', [L(WT, 7, .4, 0, 14, 3000, .1, 1.5, 1, .8, 2.2), L(WT, 7, .8, 7, 10, 3000, .1, 1.5, 1, .8, 2.2, .4)], reverb=.55, rvSize=.8, chorus=.3)
add('Pads', 'Glace Pilée', [L(WT, 3, .6, 12, 8, 8000, 0, .9, 1, .6, 2, .5), L(VA, SAW, .1, 0, 16, 2200, .1, .9, 1, .8, 2)], reverb=.6, rvSize=.9, salad=1, width=1.7, tomato=1, delay=.18, delayDiv=0)
# ---------------- Plucks
add('Plucks', 'Pluck Cornichon', [L(VA, SAW, .1, 0, 8, 1600, .3, .002, .3, 0, .25)], env=.55, reverb=.25, tomato=1, delay=.25)
add('Plucks', 'Pluck Sésame', [L(WT, 5, .5, 0, 6, 1800, .2, .002, .35, 0, .3), L(VA, SIN, 0, 12, 0, 9000, 0, .002, .15, 0, .2, .3)], env=.5, reverb=.3, tomato=1, delay=.22)
add('Plucks', 'Pluck Cristal', [L(FM, 4, .3, 0, 0, 9000, 0, .002, .4, 0, .4)], reverb=.35, tomato=1, delay=.25, delayDiv=1)
add('Plucks', 'Pluck Brioche', [L(VA, PUL, .3, 0, 6, 2000, .25, .002, .3, 0, .25), L(VA, SAW, 0, -12, 4, 1200, .2, .002, .4, 0, .3, .5)], bun=1, sc=.35, env=.45, reverb=.2)
add('Plucks', 'Kalimba Grill', [L(FM, 6, .2, 0, 0, 7000, 0, .001, .5, 0, .45), L(VA, SIN, 0, 0, 0, 5000, 0, .001, .4, 0, .4, .5)], reverb=.3, tomato=1, delay=.18)
add('Plucks', 'Harpe Oignon', [L(WT, 2, .3, 0, 5, 3500, .1, .002, .8, 0, .7)], env=.35, reverb=.4, fried=1, vinyl=.35)
add('Plucks', 'Pluck Neige', [L(VA, TRI, 0, 12, 4, 6000, 0, .001, .35, 0, .35), L(WT, 3, .5, 0, 3, 8000, 0, .001, .5, 0, .5, .4)], reverb=.45, rvSize=.7, tomato=1, delay=.25, delayDiv=1, salad=1)
add('Plucks', 'Pluck Steak', [L(VA, SAW, .3, 0, 10, 2400, .3, .002, .25, .1, .2), L(VA, SIN, 0, -12, 0, 800, 0, .002, .3, .1, .2, .5)], env=.4, bite=.2, reverb=.2)
# ---------------- Arp (sons pensés pour les arpèges et séquences)
add('Arp', 'Séquence Frites', [L(VA, SAW, .1, 0, 6, 2200, .3, .002, .18, 0, .15)], env=.5, tomato=1, delay=.3, delayDiv=1, reverb=.15)
add('Arp', 'Arp Chicken', [L(VA, SAW, .2, 0, 8, 3500, .2, .002, .3, .4, .2), L(VA, PUL, .3, 12, 6, 4000, .2, .002, .3, .4, .2), L(WT, 2, .5, 0, 6, 5000, .1, .002, .3, .4, .2)], meat=1, stutter=1, reverb=.2, tomato=1, delay=.15)
add('Arp', 'Arp Verre', [L(WT, 3, .3, 12, 3, 9000, 0, .002, .3, 0, .3)], tomato=1, delay=.35, delayDiv=3, reverb=.3)
add('Arp', 'Pulse Drive-In', [L(VA, PUL, .5, 0, 4, 3000, .35, .002, .2, .1, .15)], env=.4, bite=.3, tomato=1, delay=.25, delayDiv=1)
add('Arp', 'Arp Comptoir', [L(FM, 1, .3, 0, 0, 7000, 0, .002, .3, 0, .25), L(VA, SIN, 0, -12, 0, 1500, 0, .002, .3, 0, .25, .4)], tomato=1, delay=.3, reverb=.2)
add('Arp', 'Stutter x8', [L(VA, SAW, .2, 0, 10, 3000, .2, .005, .3, .8, .2), L(VA, SIN, 0, 12, 0, 6000, 0, .005, .3, .8, .2)], meat=1, stutter=2, reverb=.15)
add('Arp', 'Séquence Néon', [L(WT, 2, .7, 0, 6, 2600, .4, .002, .2, .1, .2)], env=.5, juice=.3, lfoSync=1, lfoDiv=1, lfoDest=1, tomato=1, delay=.2)
add('Arp', 'Arp Sauce Blanche', [L(WT, 0, .6, 0, 8, 4000, .2, .002, .35, .2, .3), L(VA, TRI, 0, 12, 3, 6000, 0, .002, .25, 0, .2, .3)], tomato=1, delay=.28, delayDiv=2, reverb=.3, chorus=.2)
# ---------------- Textures
add('Textures', 'Friteuse', [L(WT, 7, .5, 0, 20, 2500, .3, .4, 1, .7, 1.5)], fried=1, vinyl=.7, raw=1, hiss=.5, reverb=.45, juice=.3, lfoDest=1, lfoRate=.2)
add('Textures', 'Néon Qui Grésille', [L(FM, 6, .6, 0, 0, 5000, .2, .3, 1, .6, 1.5), L(WT, 4, .6, 12, 20, 3000, .3, .5, 1, .6, 1.5, .4)], fried=1, vinyl=.6, reverb=.5, rvSize=.8)
add('Textures', 'Parking Drive', [L(VA, SAW, 0, -12, 35, 900, .4, 1, 1, .8, 2), L(WT, 6, .8, 0, 25, 1200, .3, 1.5, 1, .8, 2, .5)], ftype=1, raw=1, hiss=.6, reverb=.6, rvSize=.9, juice=.25, lfoRate=.1)
add('Textures', 'Vapeur Cuisine', [L(WT, 0, .9, 0, 30, 1500, .6, 1.5, 1, .8, 2.5)], ftype=3, raw=1, hiss=.5, reverb=.6, juice=.4, lfoDest=1, lfoRate=.07)
add('Textures', 'Cloche Hantée', [L(WT, 3, .9, 0, 10, 6000, .1, .8, 1, .7, 2.5), L(FM, 6, .4, -12, 0, 3000, 0, 1, 1, .6, 2.5, .4)], reverb=.7, rvSize=.95, tomato=1, delay=.2, delayDiv=0)
add('Textures', 'Radio Diner', [L(WT, 1, .5, 0, 6, 2500, .2, .3, 1, .8, 1)], ftype=3, fried=1, vinyl=.8, raw=1, hiss=.4, reverb=.25, bite=.3)
add('Textures', 'Grésil Stéréo', [L(WT, 7, .9, 12, 25, 7000, .1, .6, 1, .6, 1.8), L(WT, 5, .1, 0, 25, 4000, .1, .6, 1, .6, 1.8, .5, .6)], salad=1, width=1.9, reverb=.55)
add('Textures', 'Four Chaud', [L(VA, SIN, .9, -12, 15, 700, .5, 1, 1, .8, 2), L(WT, 6, .5, 0, 18, 1200, .3, 1, 1, .8, 2, .5)], ftype=1, bite=.4, raw=1, hiss=.45, reverb=.5)
# ---------------- Amapiano
add('Amapiano', 'Log Drum Classique', [L(FM, 7, .55, -12, 0, 2500, 0, .001, .35, 0, .3), L(VA, SIN, 0, -12, 0, 500, 0, .001, .4, 0, .3, .5)], velo=.6, reverb=.1)
add('Amapiano', 'Log Drum Grillé', [L(FM, 7, .75, -12, 0, 3000, .1, .001, .3, 0, .25)], bite=.35, velo=.6, reverb=.08)
add('Amapiano', 'Log Drum Profond', [L(FM, 7, .4, -24, 0, 1500, 0, .001, .5, 0, .35), L(VA, SIN, 0, -24, 0, 300, 0, .001, .5, 0, .4, .6)], ftype=1, velo=.6, reverb=0)
add('Amapiano', 'Piano Amapiano', [L(FM, 1, .25, 0, 3, 6000, 0, .002, 1, .2, .5), L(WT, 1, .5, 12, 4, 7000, 0, .002, .6, .1, .4, .3)], chorus=.25, reverb=.35, tomato=1, delay=.15)
add('Amapiano', 'Pad Joburg', [L(WT, 0, .4, 0, 12, 2800, .1, .6, 1, .8, 1.5), L(VA, SAW, 0, 0, 16, 2000, .1, .6, 1, .8, 1.5, .5)], meat=2, sc=.6, chorus=.35, reverb=.5)
add('Amapiano', 'Shaker Synth', [L(WT, 7, .9, 24, 30, 9000, 0, .001, .08, 0, .08)], ftype=2, reverb=.2, velo=.8)
add('Amapiano', 'Lead Private School', [L(VA, SIN, .4, 12, 4, 9000, 0, .01, .3, .8, .3), L(FM, 0, .2, 12, 0, 9000, 0, .01, .4, .5, .3, .35)], glide=.05, juice=.2, lfoDest=0, lfoRate=5, reverb=.35, tomato=1, delay=.25, delayDiv=1)
add('Amapiano', 'Bass Groove Pain', [L(FM, 3, .4, -12, 0, 2200, 0, .002, .4, .3, .2), L(VA, SIN, 0, -12, 0, 600, 0, .002, .4, .5, .2, .5)], bun=1, sc=.45, reverb=0)
# ---------------- Afro
add('Afro', 'Afro Pluck', [L(VA, TRI, 0, 12, 3, 5000, 0, .001, .3, 0, .3), L(FM, 1, .2, 0, 0, 6000, 0, .001, .3, 0, .3, .5)], reverb=.3, tomato=1, delay=.22, delayDiv=1)
add('Afro', 'Guitare Sébène', [L(WT, 2, .4, 12, 4, 4200, .2, .002, .45, 0, .35)], env=.25, chorus=.3, tomato=1, delay=.2, delayDiv=4, reverb=.2)
add('Afro', 'Kalimba Lagos', [L(FM, 6, .15, 12, 0, 8000, 0, .001, .45, 0, .4)], reverb=.35, tomato=1, delay=.2)
add('Afro', 'Lead Afrobeats', [L(VA, PUL, .4, 12, 6, 5500, .2, .01, .3, .8, .25), L(VA, SAW, .1, 12, 8, 5000, .15, lvl=.4)], glide=.04, chorus=.2, reverb=.3, tomato=1, delay=.2)
add('Afro', 'Pad Lagos', [L(WT, 0, .5, 0, 10, 3200, .1, .5, 1, .8, 1.4), L(VA, TRI, 0, 12, 6, 4000, 0, .5, 1, .8, 1.4, .4)], chorus=.35, reverb=.5)
add('Afro', 'Marimba Suya', [L(FM, 2, .25, 0, 0, 6000, 0, .001, .5, 0, .4), L(VA, SIN, 0, 0, 0, 3000, 0, .001, .4, 0, .3, .5)], reverb=.25, velo=.85)
add('Afro', 'Basse Afro', [L(VA, SIN, .25, -12, 0, 1200, 0, .003, .4, .7, .15), L(VA, TRI, 0, -12, 0, 1000, 0, .003, .3, .4, .15, .4)], reverb=0, velo=.5)
add('Afro', 'Cuivres Maquis', [L(VA, SAW, .2, 0, 12, 2200, .2, .04, .4, .7, .25), L(VA, SAW, .2, 12, -10, 2600, .2, .05, .4, .7, .25, .4)], env=.35, chorus=.2, reverb=.3)
# ---------------- Trap
add('Trap', '808 Burger', [L(VA, SIN, .2, -24, 0, 1200, 0, .002, 1.5, .4, .4)], glide=.07, bite=.3, velo=.4, reverb=0)
add('Trap', '808 Moutarde', [L(VA, SIN, .5, -24, 0, 1500, 0, .002, 1.8, .3, .5), L(VA, SAW, .2, -24, 0, 600, .2, .002, 1, .2, .4, .2)], glide=.06, bite=.5, ftype=1, velo=.4, reverb=0)
add('Trap', 'Bell Trap', [L(FM, 6, .35, 12, 0, 9000, 0, .001, 1.2, 0, 1)], reverb=.35, tomato=1, delay=.2, delayDiv=1)
add('Trap', 'Flûte Fumée', [L(VA, SIN, .15, 12, 4, 5000, 0, .05, .3, .9, .4)], raw=1, hiss=.5, juice=.2, lfoDest=0, lfoRate=5, reverb=.4, tomato=1, delay=.2)
add('Trap', 'Lead Drill', [L(VA, SIN, .5, 12, 0, 8000, 0, .005, .3, .8, .2)], glide=.1, juice=.15, lfoDest=0, reverb=.25, tomato=1, delay=.18, delayDiv=3)
add('Trap', 'Pad Nuit Trap', [L(WT, 6, .4, 0, 14, 2200, .1, .6, 1, .8, 1.6), L(VA, SAW, 0, 0, 18, 1600, .1, .6, 1, .8, 1.6, .5)], ftype=1, reverb=.55, rvSize=.8, chorus=.25)
add('Trap', 'Piano Sombre', [L(FM, 0, .2, 0, 2, 4000, 0, .002, 1.5, .1, .8)], reverb=.45, fried=1, vinyl=.4)
add('Trap', 'Pluck Glacé', [L(WT, 3, .2, 12, 3, 9000, 0, .001, .3, 0, .3)], reverb=.4, tomato=1, delay=.3, delayDiv=3, salad=1)
# ---------------- EDM
add('EDM', 'Supersaw XXL', [L(VA, SAW, 0, 0, 22, 9000, .1, .01, .5, .9, .4), L(VA, SAW, 0, 0, -22, 9000, .1, .01, .5, .9, .4, pan=.5), L(VA, SAW, 0, 12, 18, 9000, .05, .01, .5, .9, .4, .45, -.5), L(VA, SAW, .5, -12, 8, 6000, .1, .01, .5, .9, .4, .45)], chorus=.2, salad=1, width=1.6, reverb=.35)
add('EDM', 'Pumping Brioche', [L(VA, SIN, 0, -12, 0, 1200, 0, .002, .3, .9, .2), L(VA, SAW, 0, 0, 20, 7000, .1, .01, .5, .9, .4)], bun=1, sc=.85, reverb=.3, salad=1)
add('EDM', 'Big Room Grill', [L(VA, PUL, .3, 0, 12, 4000, .3, .003, .4, .7, .3), L(VA, SAW, .2, -12, 10, 3000, .2, .003, .4, .7, .3)], bite=.45, env=.3, reverb=.4)
add('EDM', 'Chicken Gate', [L(VA, SAW, 0, 0, 20, 6000, .1, .01, .5, .9, .3), L(VA, PUL, .5, 12, 10, 6000, .1, .01, .5, .9, .3), L(WT, 5, .4, 0, 14, 7000, .05, .01, .5, .9, .3)], meat=1, stutter=1, reverb=.3)
add('EDM', 'Future Bass Mayo', [L(VA, SAW, .3, 0, 25, 5000, .2, .02, .6, .8, .4), L(WT, 5, .5, 12, 15, 6000, .1, .02, .6, .8, .4, .5)], juice=.3, lfoSync=1, lfoDiv=4, lfoDest=2, chorus=.3, reverb=.4)
add('EDM', 'Pluck Festival', [L(VA, SAW, 0, 0, 18, 2500, .2, .002, .3, 0, .3), L(VA, SAW, 0, 12, -18, 3000, .2, .002, .3, 0, .3, .4)], env=.5, reverb=.4, tomato=1, delay=.2, delayDiv=1, salad=1)
add('EDM', 'Riser Ketchup', [L(WT, 7, .3, 0, 30, 800, .4, 2.5, 1, 1, 1)], juice=.5, lfoDest=1, lfoRate=.12, reverb=.5, raw=1, hiss=.4)
add('EDM', 'Lead Trance', [L(VA, SAW, 0, 0, 16, 7000, .15, .005, .4, .8, .3), L(VA, PUL, .5, 0, -12, 7000, .1, .005, .4, .8, .3, .5)], chorus=.25, tomato=1, delay=.25, delayDiv=1, reverb=.35)
# ---------------- Signature (recettes complètes)
add('Signature', 'Le Classique', [L(VA, SAW, .2, 0, 10, 4000, .2), L(WT, 1, .5, 12, 6, 6000, .1, lvl=.4), L(FM, 0, .3, 0, 0, 6000, 0, lvl=.4), L(VA, SIN, 0, -12, 0, 1000, 0, lvl=.45)], chorus=.2, reverb=.25, tomato=1, salad=1, delay=.15)
add('Signature', 'Le Double Cheese', [L(VA, SAW, .4, 0, 14, 3000, .3, .005, .4, .7, .3), L(VA, SAW, .4, 0, -14, 3000, .3, .005, .4, .7, .3)], bite=.35, chorus=.35, reverb=.2)
add('Signature', 'Le Brioché', [L(WT, 0, .4, 0, 10, 3500, .1, .3, 1, .8, 1), L(VA, SAW, .2, 0, 12, 4000, .1, .3, 1, .8, 1)], bun=1, sc=.6, reverb=.4, chorus=.3)
add('Signature', 'Le Chicken Croustillant', [L(VA, PUL, .4, 0, 8, 4000, .2), L(FM, 1, .3, 12, 0, 6000, 0), L(WT, 2, .5, 0, 8, 5000, .1), L(VA, SAW, .1, -12, 6, 2000, .1)], meat=1, stutter=2, reverb=.25, fried=1, vinyl=.3)
add('Signature', 'Le Veggie', [L(WT, 5, .4, 0, 8, 6000, .05, .01, .5, .8, .4), L(FM, 0, .2, 12, 0, 7000, 0, .01, .5, .6, .4, .4), L(VA, SAW, 0, 0, 16, 2500, .1, .4, 1, .8, 1.2), L(WT, 0, .6, 0, 12, 3000, .1, .4, 1, .8, 1.2)], meat=2, sc=.75, reverb=.4, chorus=.25)
add('Signature', 'Le Smash', [L(VA, SAW, .5, -12, 20, 1500, .3), L(VA, PUL, .5, 0, 10, 2500, .3)], bite=.6, ftype=1, reverb=.15)
add('Signature', 'Le Royal', [L(FM, 0, .3, 0, 3, 6000, 0, .003, 1.2, .3, .6), L(WT, 1, .6, 0, 4, 8000, 0, .003, .6, .4, .6), L(VA, SAW, .1, 0, 14, 2500, .1, .4, 1, .7, 1.2), L(VA, SIN, 0, -12, 0, 900, 0, .003, .8, .6, .6)], chorus=.3, reverb=.45, rvSize=.7, salad=1, tomato=1, delay=.15)
add('Signature', 'Le Menu Maxi', [L(VA, SAW, 0, 0, 22, 7000, .1, .01, .5, .9, .4), L(VA, SAW, 0, 12, -18, 7000, .1, .01, .5, .9, .4), L(WT, 5, .5, 0, 14, 8000, .05, .01, .5, .9, .4), L(VA, SIN, 0, -12, 0, 900, 0, .01, .5, .9, .4)], salad=1, width=1.7, chorus=.25, reverb=.4, tomato=1, delay=.18)

# ---------------- écriture
assert len({n for _, n, _, _ in P}) == len(P), 'noms en double'
def f(v): return f'{float(v):g}f' if '.' in f'{float(v):g}' or 'e' in f'{float(v):g}' else f'{float(v):g}.f'
out = ['#pragma once', '// BURGER TRONIC — presets d\'usine (généré par tools/generate_presets.py, ne pas modifier à la main)', '#include "BurgerEngine.h"', 'namespace bt', '{',
       'struct PresetDef { const char* category; const char* name; float L[4][14]; int bun, meat, stutter; float sc; int ftype; float tone, res, env, bite, juice, lfoRate; int lfoSync, lfoDiv, lfoDest;',
       '                   float mix, chorus, reverb, rvSize; int tomato; float delay; int delayDiv; float delayFb; int salad; float width; int fried; float vinyl; int raw; float hiss; float glide, velo, level; };',
       'inline constexpr PresetDef kPresets[] = {']
cats = []
for cat, name, layers, d in P:
    if cat not in cats: cats.append(cat)
    lv = levels.get(name, 0.0)
    Ls = ', '.join('{ ' + ', '.join(f(x) for x in l) + ' }' for l in layers)
    out.append(f'    {{ "{cat}", "{name}", {{ {Ls} }}, {d["bun"]}, {d["meat"]}, {d["stutter"]}, {f(d["sc"])}, {d["ftype"]}, {f(d["tone"])}, {f(d["res"])}, {f(d["env"])}, {f(d["bite"])}, {f(d["juice"])}, {f(d["lfoRate"])}, {d["lfoSync"]}, {d["lfoDiv"]}, {d["lfoDest"]},')
    out.append(f'      {f(d["mix"])}, {f(d["chorus"])}, {f(d["reverb"])}, {f(d["rvSize"])}, {d["tomato"]}, {f(d["delay"])}, {d["delayDiv"]}, {f(d["delayFb"])}, {d["salad"]}, {f(d["width"])}, {d["fried"]}, {f(d["vinyl"])}, {d["raw"]}, {f(d["hiss"])}, {f(d["glide"])}, {f(d["velo"])}, {f(lv)} }},')
out += ['};', 'inline constexpr int kNumPresets = (int) (sizeof (kPresets) / sizeof (kPresets[0]));',
        'inline constexpr const char* kCategories[] = { ' + ', '.join(f'"{c}"' for c in cats) + ' };',
        f'inline constexpr int kNumCategories = {len(cats)};',
        'inline Params toParams (const PresetDef& d)',
        '{',
        '    Params p;',
        '    for (int l = 0; l < kLayers; ++l)',
        '    {',
        '        auto& q = p.layer[l]; const float* v = d.L[l];',
        '        q.on = v[0] > .5f; q.engine = (int) v[1]; q.wave = (int) v[2]; q.shape = v[3]; q.tune = v[4]; q.detune = v[5]; q.cutoff = v[6]; q.res = v[7];',
        '        q.a = v[8]; q.d = v[9]; q.s = v[10]; q.r = v[11]; q.level = v[12]; q.pan = v[13];',
        '    }',
        '    p.bun = d.bun; p.meat = d.meat; p.stutter = d.stutter; p.scAmount = d.sc; p.filterType = d.ftype; p.tone = d.tone; p.res = d.res; p.envAmt = d.env; p.bite = d.bite;',
        '    p.juice = d.juice; p.lfoRate = d.lfoRate; p.lfoSync = d.lfoSync != 0; p.lfoDiv = d.lfoDiv; p.lfoDest = d.lfoDest; p.mix = d.mix; p.chorus = d.chorus; p.reverb = d.reverb; p.reverbSize = d.rvSize;',
        '    p.tomato = d.tomato != 0; p.delay = d.delay; p.delayDiv = d.delayDiv; p.delayFb = d.delayFb; p.salad = d.salad != 0; p.width = d.width; p.friedOnion = d.fried != 0; p.vinyl = d.vinyl;',
        '    p.rawOnion = d.raw != 0; p.hiss = d.hiss; p.glide = d.glide; p.velo = d.velo; p.level = d.level; p.mayo = 0; p.ketchup = 0.5f;',
        '    return p;',
        '}',
        '} // namespace bt', '']
open(os.path.join(HERE, '..', 'source', 'engine', 'Presets.h'), 'w', encoding='utf-8').write('\n'.join(out))
print(len(P), 'presets,', len(cats), 'catégories')
