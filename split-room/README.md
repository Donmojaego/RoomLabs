# SPLIT ROOM

Instrument Room Labs Audio / ToonToy. Importez un WAV, MP3, AIFF ou FLAC, puis lancez **SEPARATE STEMS**. La version de démonstration génère cinq bandes pour essayer le lecteur en l’absence de modèle. Le message en façade indique le mode utilisé. Durée maximale d’un fichier par instance : trois minutes.

## Jeu et routage

Les notes MIDI 36–47 jouent Drums, 48–59 Bass, 60–71 Keys / Harmony, 72–83 Perc et 84–95 Vocal / Lead. Chaque groupe est chromatique et son premier demi-ton est la hauteur d’origine. Le contrôle Pitch offre une plage de ±24 demi-tons. L’enveloppe ADSR s’applique aux voix, et les gammes C majeur et C mineur quantifient les trois derniers groupes. A/B compare deux gains Master. Le bouton FX sélectionne les stems traités par le rack. Quand le transport du DAW renseigne sa position, le stutter s’active sur la prochaine division, avec une horloge interne à 120 BPM en autonome.

Le worker décode, rééchantillonne à 44,1 kHz stéréo, sépare et prépare les vues de forme d’onde. Trois emplacements à états atomiques permettent de publier un résultat immuable au thread audio. La longueur de fichier, les allocations des buffers et les appels ONNX sont gérés par le worker. Le lecteur MIDI rééchantillonne à la fréquence du DAW et annonce une latence de lecture nulle. L’attente de séparation intervient avant le déclenchement MIDI. Les valeurs d’automation et le chemin du fichier source sont enregistrés avec la session. Une restauration relance la préparation si le fichier original est accessible. Les formes d’onde sont dérivées des crêtes du résultat.

## Compiler

À la racine du dépôt, sur Windows avec Visual Studio 2022 et CMake :

```powershell
cmake -S split-room -B split-room/build -G "Visual Studio 17 2022" -A x64
cmake --build split-room/build --config Release --target SplitRoom_VST3 SplitRoom_Standalone
```

Sur macOS avec Xcode :

```sh
cmake -S split-room -B split-room/build -G Xcode '-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64' -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
cmake --build split-room/build --config Release --target SplitRoom_VST3 SplitRoom_AU SplitRoom_Standalone
```

Les sorties sont dans `split-room/build/SplitRoom_artefacts/Release`. Pour compiler avec ONNX Runtime CPU, ajoutez `-DONNXRUNTIME_ROOT=/chemin/vers/le/sdk` à la commande de configuration. Le SDK doit présenter les répertoires `include` et `lib`. Pour un build universel macOS, utilisez un SDK universel. Le build macOS destiné à la distribution doit embarquer et signer la dylib correspondante. Sur Windows, le build copie la DLL à côté du module. Le script Inno Setup installe le VST3 et l’application autonome avec des cases séparées.

## Contrat ONNX et export hors ligne

Le graphe attend un mix float32 `[1,2,N]` à 44,1 kHz et retourne des stems float32 `[1,S,2,N]`. `N` est fixe, entre 1024 et 441000. Le worker traite des fenêtres à 50 % de recouvrement, avec pondération et normalisation du recouvrement. Le mapping accepté est :

- 4 sorties HTDemucs : drums, bass, other, vocals. La piste Perc est silencieuse.
- 5 sorties : drums, bass, harmony, perc, vocals. Cette configuration nécessite un modèle qui sépare explicitement Perc.
- 6 sorties HTDemucs : drums, bass, other, vocals, guitar, piano. Keys / Harmony regroupe other, guitar et piano. Perc reste silencieuse.

```sh
python -m pip install "demucs-onnx[export]" onnxruntime
python split-room/tools/export_demucs.py split-room/Models/split-room.onnx --model htdemucs
```

Placez le fichier exporté et ses éventuelles données externes dans `%APPDATA%/Room Labs Audio/Split Room/Models` sur Windows, ou `~/Library/Room Labs Audio/Split Room/Models` sur macOS. L’export utilise Python et PyTorch. Le plugin utilise ONNX Runtime C++ pour lire le résultat. Cette base utilise le CPU. CoreML, DirectML et les graphes RoFormer avec prétraitements spécifiques restent à intégrer. La bibliothèque de familles, la détection BPM/tonalité du morceau et l’export WAV des stems ne font pas partie de cette base.

[API C++ ONNX Runtime](https://onnxruntime.ai/docs/get-started/with-cpp.html) · [Exporteur HTDemucs](https://github.com/StemSplit/demucs-onnx)

## Vérifications et profil de rendu

Configurez avec `-DSPLIT_ROOM_CHECKS=ON`, compilez la cible `SplitRoomChecks`, puis exécutez `ctest --test-dir split-room/build -C Release --output-on-failure`. Le test Windows vérifie l’import, le jeu MIDI polyphonique et la restauration du chemin audio à 44,1, 48 et 96 kHz avec des blocs de 32, 257 et 1024 échantillons. Avec le SDK activé, `SplitRoomChecks --model chemin/du/modèle.onnx` teste le contrat avec un graphe local compatible.

L’éditeur conserve les PNG et leurs caches par taille et échelle. Le timer de 24 Hz s’arrête lorsque l’éditeur est masqué, y compris via son conteneur JUCE, et évite un nouveau dessin tant que les données visibles restent stables. La taille d’ouverture et les limites sont bornées par la zone utile de l’écran. Le coût multi-instance en DAW reste à mesurer sur le poste cible.
