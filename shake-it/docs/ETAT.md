# Shake It — état du projet (20/11/2026, v0.1.0)

Fait et vérifié :
- Cahier des charges v1 (doc « Shake It · Cahier des charges v1 »).
- Moteur 808 / Sub / Moog-style / Pincée, mono legato, glide, 95 presets : tous les tests OK (docs/RAPPORT-TESTS.md).
- Plugin complet compilé sous Linux (VST3 + application autonome) : interface ouverte, presets reçus, images servies.
- Interface animée (ui/index.html) : grosse caisse, danseur 3 poses (neutre / impact / rebond), potards, presets,
  thèmes bronze / émeraude / bleu clair, modes Animé / Réduit / Statique, zoom 50–200 %, clavier jouable, F2 = mesures.
- Animation mesurée dans un navigateur : 60 i/s, rendu < 0,4 ms, 5 instances OK, arrêt au silence, Statique sans redessin.
- Workflow GitHub Actions (Windows + macOS, tests, pluginval, auval), installeurs Inno Setup et DMG.

En attente :
1. Ghislain crée le dépôt GitHub vide `shake-it` → Claude pousse, GitHub compile Windows et Mac.
2. Test dans FL Studio et sur Mac M1 (son, glide, animation, 5 instances, F2).
3. Tenues : 3 poses par tenue supplémentaire (même cadrage, même échelle).

## v0.3.1 (03/12/2026)
- Vues de dos de Cinéa et Nova : un preset sur deux les montre de dos (mémorisé dans le projet).

## v0.3.0 (03/12/2026)
- Chaque preset choisit sa danseuse : Sub = Ceylon, Bass = Emi, Moog = Léa, 808 = Ambre, 808 modernes et « Trap Maison » = Cinéa, Samples = Nova (changer de modèle change aussi la danseuse).
- Noms : Émeraude → Emi, Platine → Léa, Sienna → Cinéa.
- Ambre recentrée et redétourée (traînées lumineuses retirées).
- Mode Réduit supprimé (Animé / Statique) ; les anciennes sessions en Réduit s'ouvrent en Animé.
- Plus de Punch ou de Glide = danse plus rapide.
- +20 presets (155).
- En attente : poses de dos des danseuses (face / dos selon le preset).

## v0.2.0 (01/12/2026)
- Mode **SAMPLE** : 47 vrais samples 808 / basses (pack fourni par Ghislain), racine mesurée, transposition Hermite, glide et legato conservés. Choix ◀ ▶ ou liste sous les modèles. Sources : `samples/SOURCES.txt`.
- **ADSR** complète : Attack (0–5 s), Decay, **Sustain** (nouveau, 0 % = son des presets existants), Release (jusqu'à 10 s).
- **Niveau** : -3 dB internes sur tous les sons (aligné sur les instruments du commerce) ; MASTER réglable jusqu'à +12 dB.
- **4 nouvelles danseuses** (Platine, Ambre, Sienna, Nova : 3 poses chacune) + **menu ANIM** : Auto (selon l'instrument), Twerk, Hanches, Rebond, Vague ; déformation plus fine (120 bandes au lieu de 40).
- +20 presets « Samples 808 » (135 au total).
