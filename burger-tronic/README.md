# BURGER TRONIC — Room Labs Audio

Synthétiseur hybride à 4 couches en forme de burger. Fermé, il se joue avec 6 macros ; **OPEN** déplie les étages du burger et fait apparaître un tiroir de réglages par couche.

- **Version : 0.1.0** — statut *À tester* (essais FL Studio et Mac en cours)
- **Télécharger :** [Windows (.exe)](https://github.com/Donmojaego/RoomLabs/releases/download/burgertronic-v0.1.0/BurgerTronic-Setup-0.1.0.exe) · [macOS (.dmg)](https://github.com/Donmojaego/RoomLabs/releases/download/burgertronic-v0.1.0/BurgerTronic-macOS-0.1.0.dmg) · [toutes les versions](https://github.com/Donmojaego/RoomLabs/releases?q=burgertronic)
- **Formats :** VST3 Windows, VST3 + AU macOS (Apple Silicon et Intel, macOS 11+), application autonome
- **Site :** https://roomlabsaudio.com/plugins

## Le son

| Élément | Rôle |
|---|---|
| 4 couches | Chacune : 2 oscillateurs VA (Sinus, Triangle, Saw, Pulse), Wavetable (8 tables) ou FM (8 rapports, dont Log Drum), filtre, ADSR, niveau, pan |
| Pain | Classique = 4 couches · Brioche = 2 couches + sidechain interne |
| Viande | Steak = couches en parallèle · Chicken = stutter entre couches x2 / x4 / x8 au tempo · Veggie = couches 3-4 en sidechain |
| Garnitures | Tomate = delay · Salade = largeur stéréo (basses au centre) · Oignon frit = grain vinyle · Oignon cru = souffle analogique |
| Macros | Bite = saturation · Tone = filtre global · Juice = modulation · Mix = couches A / B · Mayo = volume master · Ketchup = dosage des effets |
| Presets | 96, en 12 catégories : Leads, Bass, Keys, Pads, Plucks, Arp, Textures, Amapiano, Afro, Trap, EDM, Signature |

Tous les réglages sont lissés (aucun clic en tournant un bouton, en changeant de preset ou de recette). Le master intègre −2 dB et une protection douce au-delà de −1 dBFS.

## Vérifications à chaque compilation

- Vérificateur anti-bug / anti-clipping (`tests/EngineTest.cpp`) : crêtes ≤ −1 dBFS sur tous les presets, pas de NaN ni de DC, pas de note bloquée, volumes cohérents (±3 dB), transitions sans clic, 44,1 / 48 / 96 kHz, rendu identique quelle que soit la taille des blocs.
- pluginval niveau 7 (VST3 Windows, VST3 et AU macOS) et auval.
- Rapports joints à chaque release : `RAPPORT-TESTS.md`, `RAPPORT-MAC.md`.

## Développement

- Moteur sans JUCE : `source/engine/BurgerEngine.*`
- Presets : `tools/generate_presets.py` → `source/engine/Presets.h` (niveaux calibrés par `BurgerEngineTest --calibrate` → `tools/levels.json`)
- Sprites : `tools/prepare_assets.py` découpe la planche de Ghislain (`tools/source/planche_source.png`) → `ui/assets/`
- Interface : `ui/index.html` (fonctionne aussi seule comme aperçu)
- Tests rapides : `g++ -std=c++20 -O2 -Isource tests/EngineTest.cpp source/engine/BurgerEngine.cpp -o EngineTest && ./EngineTest RAPPORT-TESTS.md`
- Identifiants figés : code plugin `BgTr`, fabricant `Rmlb`, tag de release `burgertronic-v<version>`

## Licence

Logiciel commercial propriétaire de Room Labs Audio — voir [LICENSE.md](LICENSE.md) (français faisant foi, anglais) et le fichier [LICENSE](../LICENSE) du dépôt. Les sons créés avec le plugin sont libres d'utilisation ; la copie du concept de design et des combinaisons d'effets est interdite.

© 2026 Room Labs Audio · ℗ 2026 Room Labs Audio
