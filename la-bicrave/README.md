# LA BICRAVE — Room Labs Audio

Instrument virtuel hybride MIDI (VST3, AU, Standalone). Le coffre ouvert d'une voiture est l'interface ;
la famille du preset choisit la voiture, le décor, les potards et les sachets.

- Moteur : `source/engine/BicraveEngine.*` (12 voix, 5 oscillateurs + corde pincée + souffle, ADSR, filtre, drive, arpège, DÉTAIL → SEMI → PIÈCE).
- Presets : `tools/generate_presets.py` → `source/engine/Presets.h` ; niveaux calibrés par `EngineTest --calibrate` (`tools/levels.json`).
- Assets : `tools/prepare_assets.py <pack>` (détourage du blanc).
- Tests : `tests/EngineTest.cpp` (anti-clipping, NaN, DC, cohérence des volumes, blocs, fréquences d'échantillonnage, arpège, géométrie du carré).
