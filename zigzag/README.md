# ZigZag 0.1.0

Effet de panoramique automatique Room Labs Audio. Les six modes partagent les mêmes paramètres, quel que soit le décor.

## Aperçu

Ouvrir [ui/index.html](ui/index.html) dans un navigateur. Les commandes et les indicateurs fonctionnent en simulation à 120 BPM. Le décor et les contrôles sont identiques dans la WebView JUCE.

Les images de l’archive ont été redimensionnées pour l’intégration. La caravane utilise les huit vues du chameau et la séquence de poussière fournie. Le volant et le globe pivotent en continu.

## Vérification DSP

```sh
cmake -S zigzag -B zigzag/build-dsp -DZIGZAG_ENGINE_ONLY=ON
cmake --build zigzag/build-dsp --config Release
ctest --test-dir zigzag/build-dsp -C Release --output-on-failure
```

Le rapport est écrit dans `zigzag/build-dsp/RAPPORT-TESTS.md`. Le moteur accepte les configurations mono, mono vers stéréo et stéréo via le processeur JUCE.

## Compilation et livraison

Le [workflow GitHub Actions](../.github/workflows/zigzag.yml) compile VST3 et Standalone sur Windows, puis VST3, AU et Standalone universels sur macOS. Il vérifie le moteur, lance pluginval niveau 7 sur les formats de plugin et ajoute auval sur macOS. Les installeurs sont assemblés après réussite des validations.

Sur `main`, chaque compilation déclenchée par une mise à jour des sources et validée sur les deux plateformes publie une préversion GitHub. Elle contient les deux installeurs, les rapports et le lien vers le commit source. Un lancement manuel peut préparer un brouillon de release.

Vérifier l’aperçu au préalable, puis tester le chargement, l’automation, les transitions et la réouverture de session dans le DAW avant la livraison.
