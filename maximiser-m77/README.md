# MAXIMISER M77

Effet mono et stéréo Room Labs Audio / TOONTOY, conçu pour la fin de chaîne. Le sélecteur conserve les trois façades de la maquette, Studio 77, Champagne et Rack Rouge. Les commandes et les vumètres sont actifs sur les trois façades.

- **Harmonic** ajoute une saturation progressive et une coloration grave et aiguë.
- **Sonic** applique du gain et accentue les extrémités du spectre.
- **Loudness** pousse davantage le gain en amont du limiteur.
- **Output** règle le niveau de la branche traitée. **Mix** dose le signal direct et le signal traité à l'entrée du limiteur. **Ceiling** règle le plafond true peak, à −0,8 dBTP par défaut. Le détecteur interpole quatre phases et le limiteur conserve une marge interne de 0,25 dB.
- Le limiteur lie les canaux gauche et droit et déclare au DAW son anticipation de 3 ms plus 12 échantillons de détection. Le bypass conserve cette compensation. **Enhance**, **Presence** et **Amount** pilotent l'intensité du mode actif, mémorisée séparément pour chaque mode. Sur Rack Rouge, **Drive** se trouve dans la barre inférieure.
- Les presets d'usine sont Arena Warmth, Maximus Harmonics, Sonic Focus, Clean Loudness et Mix Bus Guard.

Le pack fourni contient la maquette et la géométrie des calques. Les façades et les faces de potentiomètres proviennent de la maquette. Les boutons, le marquage M77 et les indications de niveau sont rendus par l'interface.

## Compilation

JUCE 8.0.15, CMake 3.22 et C++20. Les livraisons incluent VST3 et autonome pour Windows x64, et VST3, AU et autonome pour macOS universel.

```sh
cmake -S maximiser-m77 -B maximiser-m77/build
cmake --build maximiser-m77/build --config Release
ctest --test-dir maximiser-m77/build -C Release --output-on-failure
```

`M77_ENGINE_ONLY=ON` active la compilation des seuls tests audio. `M77_RENDER_SKINS=ON` ajoute l'outil d'aperçu `M77Render`.
