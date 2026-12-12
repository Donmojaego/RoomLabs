# Retro Tape

Instrument MIDI chiptune Room Labs Audio / TOONTOY, avec trois façades : Pocket Circuit, Arcade Turbo et Crystal Link. Deux oscillateurs Pulse, formes d’onde internes, bruit LFSR, ADSR, modulation, filtre et réduction de résolution Lo-Fi. Le moteur joue sans interface et accepte jusqu’à seize voix MIDI.

## Jouer

- **Synth** donne accès aux 20 banques, chacune avec 20 variantes de timbres. Les 20 architectures de presets sont communes et leurs paramètres sont déclinés par banque, pour 400 combinaisons. La sélection, le caractère, la façade et les commandes MIDI sont rappelés par le DAW.
- **Play** propose 20 jeux originaux. Choisis 15, 30 ou 60 secondes. Les flèches du clavier et la croix directionnelle pilotent le jeu. Échap libère le clavier. Les entrées MIDI continuent à piloter le synthé.
- **Arcade** isole le jeu. Le plein écran dépend de l’hôte et le bouton agrandit l’éditeur quand le plein écran du navigateur intégré est indisponible.
- **Records** conserve les cinq meilleurs scores par jeu et par durée, sous le pseudo actif, sur cet ordinateur. Les scores ne sont pas publiés en ligne.
- En fin de partie, le score produit un caractère borné et un timbre déterministe. On peut l’écouter, le charger ou le sauvegarder. Le volume du jeu est indépendant.

**Jeux** : Pixel Rally, Circuit Turbo, Cargo Run, Night Slalom, Byte Serpent, Comet Trail, Circuit Glouton, Labyrinthe Serpent, Falling Tiles, Brique Turbo, Fusion Pixel, Colonnes Flash, Orbital Patrol, Comet Shield, Astro Rescue, Magnet Sweep, Photon Paddle, Brick Foundry, Key Maze et Neon Courier.

Les images proviennent des maquettes Room Labs. Les écrans, potards, commandes et graphismes de jeu sont rendus en code. Les sons sont générés par l’instrument.

```sh
cmake -S retro-tape -B retro-tape/build
cmake --build retro-tape/build --config Release
ctest --test-dir retro-tape/build -C Release --output-on-failure
```

Sous Windows, le projet utilise le SDK WebView2 indiqué dans le workflow. L’option `RETRO_ENGINE_ONLY=ON` teste le synthétiseur seul.
