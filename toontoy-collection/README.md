# Room Labs Audio / ToonToy

Dix effets JUCE. Les références du pack Room Labs guident les façades et le choix des commandes. Les algorithmes et les paramètres sont propres à cette collection.

| Effet | Fonction |
|---|---|
| 1073 | Préampli MIC/LINE, drive de transformateur, égalisation et coupe-bas |
| SRL 7000 | Filtres, EQ quatre bandes, compresseur et ordre EQ/dynamique commutable |
| SRL 7Q | EQ quatre bandes avec fréquence, gain et Q indépendants, HPF/LPF |
| SRL G7 | Compresseur de bus stéréo, Auto Release, coupe-bas de détection et mix |
| C7 | Compresseur optique à deux réglages principaux, Compress/Limit |
| Tube7 | Compresseur à relâchement dépendant du programme, temps fixes ou manuels, lampe réactive |
| 7Q Pro | Égaliseur six bandes, FFT en direct, points manipulables, EQ dynamique et comparaison A/B |
| Spectrum 7 | Processeur six bandes, réglages rapides, deux façades Clean Studio et Platinum Luxury |
| Spectrum Max | Processeur six bandes avec seuil, ratio, attaque, relâchement et gain par bande, lookahead et modules de sortie |
| Headshot | Saturateur Tube, British, Tape et Extreme. Chaque mode sélectionne son DSP et son décor animé. |

## Compilation

```sh
cmake -S toontoy-collection -B build-headshot -DTOON_PLUGIN=headshot -DRENDER_SKINS=ON
cmake --build build-headshot --config Release --target RenderSkins EngineTest ToonPlugin_VST3 ToonPlugin_Standalone
ctest --test-dir build-headshot -C Release --output-on-failure
```

Le workflow GitHub ajoute AU sur macOS, effectue les validations d’hôte puis produit les installateurs EXE et DMG. Spectrum Max annonce une latence fixe de 18 ms à l’hôte, y compris en bypass, pour garder le signal aligné lors des changements de lookahead.

## Assets

Les panneaux viennent de `RoomLabs_ToonToy_Assets_Pack.zip`. Les capots et les personnages de Headshot sont détourés à leur définition native. Les bargraphes, la graduation et l’aiguille sont dessinés en temps réel à la taille de l’interface. Le logo vient de `RoomLabs_Logos_Prestige_Collection.zip` et utilise le dessin Éprouvette Blanc sur Noir comme masque teinté.
