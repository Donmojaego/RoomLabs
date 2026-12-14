# Room Labs Studio

Quatre plugins JUCE indépendants issus des briefs et du catalogue visuel Room Labs Audio.

| Plugin | Première version |
|---|---|
| Key Lab | Analyse de tonalité sur bus ou fichiers, profil chromatique, alternatives, relative, Camelot, clavier et accords. Trois skins. |
| Tempo Lab | Estimation sur bus et fichier, résultats détaillés, Tap, Lock, Half / Double et repères de pulsation. Trois skins. |
| La Mojance Synth | Deux oscillateurs à tables générées et limitées en bande, 16 voix, ADSR, FM, filtre multimode, sub, bruit, effets, recherche et favoris. Douze presets d’origine, deux skins et vues Wave/Orbit. |
| The Vox | Quatre sections, cinq presets de départ, filtres, de-esser, compression parallèle, saturation, doublage, délai/réverbération avec ducking, largeur et mix. Deux skins. |

Key Lab accepte jusqu’à 50 fichiers par lot. Les deux analyseurs examinent jusqu’à cinq minutes par fichier. L’écoute dans Key Lab correspond à un extrait de 25 secondes pour un fichier ouvert seul. La Mojance emploie des tables calculées localement. Les premiers presets sont des synthèses originales.

Les panneaux sont recadrés hors ligne à partir des entrées du catalogue. Le logo Prestige est fourni par Room Labs Audio. Textes, courbes, vumètres et secteurs sont produits à partir de l’état du plugin.

## Compilation et validation

```sh
cmake -S roomlabs-studio -B build-key -DSTUDIO_PLUGIN=key-lab -DRENDER_SKINS=ON
cmake --build build-key --config Release --target RenderSkins EngineTest StudioPlugin_VST3 StudioPlugin_Standalone
ctest --test-dir build-key -C Release --output-on-failure
```

Les autres valeurs de `STUDIO_PLUGIN` sont `tempo-lab`, `la-mojance` et `the-vox`. GitHub Actions valide les VST3 et les AU, puis publie les installateurs Windows et macOS. Les paramètres commerciaux Moonbase peuvent être renseignés dans le fichier de configuration prévu par le module commun.
