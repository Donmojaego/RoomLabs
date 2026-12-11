# Cassette Player

Effet mono et stéréo Room Labs Audio / TOONTOY, avec deux modes de traitement et trois habillages indépendants. Insérer le plugin sur une piste audio, sélectionner **Cassette** ou **Vinyl**, puis régler **Mix**. **Presets** charge six réglages d'usine. Le DAW rappelle tous les paramètres et le skin avec le projet.

| Skin | Commandes de façade |
| --- | --- |
| Hi-Fi Tape Deck | Wow, Flutter, Hiss, Drive, Mix et deux vumètres L/R |
| DJ Record Player | Crackle, Dust, Warp, Wear, Mix et vitesse 33/45 tr/min |
| Portable Cassette | Age (Wear), Wobble (Wow), Noise (Hiss), Mix |

La barre inférieure donne accès aux autres paramètres. Les paramètres propres au mode Cassette ou Vinyl s'entendent dans le mode correspondant. Le bypass et Mix à 0 % restituent le signal direct. Output règle le niveau de la branche traitée.

## Visuels

Le panneau DJ provient du second pack vinyle. Le disque et le bras sont deux PNG avec transparence, montés séparément. Le disque utilise son moyeu comme axe à 33⅓ ou 45 tr/min. Le bras se pose en mode Vinyl et se relève en mode Cassette ou bypass. Les panneaux Hi-Fi et Portable conservent les visuels Room Labs, avec bobines animées sur leurs propres axes. Les graduations ambre du Hi-Fi sont conservées et les aiguilles suivent les canaux L/R.

## Compilation

Windows x64 (VST3 et autonome) et macOS universel (VST3, AU et autonome). JUCE 8.0.15 est récupéré par CMake. Les installateurs sont produits par GitHub Actions après les tests audio et la validation des formats.

```sh
cmake -S cassette-player -B cassette-player/build
cmake --build cassette-player/build --config Release
ctest --test-dir cassette-player/build -C Release --output-on-failure
```

Utiliser `CASSETTE_ENGINE_ONLY=ON` pour tester le DSP seul, ou `CASSETTE_RENDER_SKINS=ON` pour générer les trois aperçus avec l'exécutable `CassetteRender`.
