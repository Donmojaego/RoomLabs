# BURGER TRONIC — Room Labs Audio

Synthétiseur hybride 4 couches (VST3 Windows / macOS, AU, Standalone). Le burger fermé donne les macros (Bite, Tone, Juice, Mix, Mayo, Ketchup) ; OPEN déplie les 4 tiroirs de couches et les onglets avancés.

- Moteur sans JUCE : `source/engine/BurgerEngine.*` (VA polyBLEP, wavetables à bande limitée, FM 2 opérateurs, SVF TPT, recette pain/viande, garnitures, lissage de tous les paramètres).
- Presets : `tools/generate_presets.py` → `source/engine/Presets.h` (niveaux calibrés par `BurgerEngineTest --calibrate` → `tools/levels.json`).
- Sprites : `tools/prepare_assets.py` découpe la planche de Ghislain (`tools/source/planche_source.png`) → `ui/assets/`.
- Interface : `ui/index.html` (fonctionne aussi seule comme aperçu).
- Tests : `g++ -std=c++20 -O2 -Isource tests/EngineTest.cpp source/engine/BurgerEngine.cpp -o EngineTest && ./EngineTest RAPPORT-TESTS.md`
- Code plugin `BgTr`, fabricant `Rmlb`, tag de release `burgertronic-v<version>`.
