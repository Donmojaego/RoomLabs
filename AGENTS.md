# Room Labs Audio — rapport complet pour continuer les plugins (Codex / autre agent)

État au **9 décembre 2026**. Auteur des plugins : Ghislain Paluku Bwamandege (DonMoja), Room Labs Audio, Bruxelles.
Dépôt principal : **https://github.com/Donmojaego/RoomLabs** (public). Ce fichier est aussi lu automatiquement par Codex (`AGENTS.md`).

---

## 1. Règles à respecter dans chaque plugin

- **Langue** : interface, rapports et réponses en **français**. Le texte de l'interface fait au moins **12 px**.
- **Design** : professionnel, avec les assets fournis par Ghislain. **Ne jamais générer de logo.** Si un asset manque, le demander.
- **Logo** dans chaque interface, discret mais toujours présent : l'éprouvette simple `common/brand/rl_eprouvette_mask.png` (blanche sur fond transparent), **teintée à la couleur du plugin ou du skin**, plus le texte « ROOM LABS AUDIO », en bas à droite. Le logo « Prestige » complet ne va pas dans les interfaces.
- **Liens officiels uniquement** : https://roomlabsaudio.com/ et https://roomlabsaudio.com/plugins
- **Fenêtres** : à l'ouverture, jamais plus de 45 % de la surface de l'écran (taille réduite automatiquement).
- **Formats** : VST3 Windows, VST3 + AU macOS (binaire universel arm64 + x86_64, macOS 11 minimum) et Standalone. **Pas de VST2.** AAX plus tard, quand les comptes Avid et iLok seront prêts.
- **Installeurs** : Windows avec Inno Setup (assistant, page licence, désinstallation), macOS avec un DMG contenant un .pkg. Les banques de sons sont **dans** l'installeur. Seule exception : LOOPY, dont les boucles sont téléchargées pendant l'installation.
- **Licence Moonbase** dans chaque plugin (`common/licensing`, voir §4). Elle est désactivée tant que le compte n'est pas prêt. Jusqu'à **3 ordinateurs** par licence.
- **Licence légale** : le fichier `LICENSE` à la racine du dépôt, plus `docs/LICENCE.txt` dans chaque plugin. Logiciel propriétaire et commercial : **interdiction de copier les concepts de design et les combinaisons d'effets spécifiques**, inspiration générale permise.
- **Métadonnées des samples** : « Room Labs Audio » ou « RLA », rien d'autre.
- **Niveaux** :
  - Presets par défaut **≤ −1 dBFS** en crête, sans clipping.
  - Plugins de traitement : sortie **0 dB** par défaut.
  - Instruments : un MASTER réglable avec de la marge vers le haut.
- **Transitions lisses** sur tous les paramètres : 10 à 50 ms, fondu croisé au bypass et au changement de preset, sans clic.
- **Presets** : +20 presets à chaque version pour Smoke, Shake It et Tortue Génial.
- **Livraison** :
  - Compiler sur GitHub Actions et donner les liens de la release.
  - Avant de compiler une grosse modification d'interface, faire un **aperçu HTML** (viewer) que Ghislain valide.
- **LISEZ-MOI obligatoire** (`docs/LISEZ-MOI.txt`) dans chaque plugin, avec le bloc commun « CRÉÉ PAR ROOM LABS AUDIO » : créé par Room Labs Audio, © / ℗, licence (propriétaire, 3 ordinateurs, interdictions), configuration requise, et **assistance : « En cas de problème, contactez-nous »** avec les liens officiels. Modèle : fin de `windup-dogs/docs/LISEZ-MOI.txt`.
- **© et ℗** affichés dans Paramètres. Économiser les crédits et les minutes de compilation.

---

## 2. Protocole de vérification (obligatoire, bloquant)

Le texte complet est dans le doc de projet `claude/protocole-validation.md`. En résumé :

1. **Version de référence** figée avant chaque retouche : tag ou commit, presets, rendu audio de référence.
2. **Tests moteur sans JUCE** (`tests/EngineTest.cpp` → exécutable `*EngineTest` ou `*RenderTest`), lancés à chaque compilation :
   - **Anti-clipping** : crête ≤ −1 dBFS sur tous les presets, aucun échantillon ≥ 1,0.
   - **Pas de NaN, Inf ni dénormaux**, pas de DC (≤ −60 dBFS), pas de clic au changement de paramètre ou de preset, pas de note bloquée.
   - **Cohérence des presets** : ±3 dB entre presets, sauf exception consignée.
   - **Rendu identique** quelle que soit la taille des blocs (1, 61, 256, 4096…), en mono comme en stéréo.
   - **Tests spécifiques** au plugin : justesse, latence, réduction mesurée, etc.
   - Le rapport `RAPPORT-TESTS.md` (en français, [OK] / [ÉCHEC]) est joint à la release. **Un seul échec fait échouer la compilation.**
3. **pluginval niveau 7** (strictness 7) sur **chaque format distribué** : VST3 Windows, VST3 + AU macOS. Plus **auval** sur macOS. Un crash, un timeout ou un test rouge bloque la livraison.
   - Pièges connus :
     - Sur Windows, pluginval est une application graphique : lancer avec `Start-Process -Wait` et des chemins de log absolus.
     - Après `replaceState`, resynchroniser la valeur normalisée des paramètres booléens et de choix (`setValueNotifyingHost`), sinon pluginval 7 échoue (« bool params not restored »).
     - Aucune allocation et aucune chaîne dans `processBlock` : mettre en cache les pointeurs `getRawParameterValue`.
4. **Essais DAW** par Ghislain (FL Studio, Mac mini M1) : écoute des transitions, automation, réouverture de session. Tant que ce n'est pas fait, le statut est « À tester ».
5. **Verdict** sur chaque livraison : **Validé pour livraison**, **À tester** ou **Bloqué**.

Commandes types :
```powershell
# Windows
& .\pluginval.exe --strictness-level 7 --verbose --validate "C:\Program Files\Common Files\VST3\SIFLOR.vst3"
```
```bash
# macOS
auval -v aufx SfDs Rmlb
pluginval --strictness-level 7 --timeout-ms 300000 --validate "SIFLOR.component"
```

---

## 3. Architecture technique commune

- **JUCE 8.0.15**, récupéré par `FetchContent` (`GIT_TAG 8.0.15`). CMake ≥ 3.22, C++20.
- **Interface en HTML/JS** dans une WebView : WebView2 sur Windows (paquet NuGet `Microsoft.Web.WebView2`, version 1.0.3485.44), WKWebView sur macOS.
  - Fichiers dans `ui/index.html` et `ui/assets/*` (webp, svg, png), compilés en BinaryData et servis **par leur nom de fichier seul**.
  - Fonctions natives JS ↔ C++ : `getState`, `setParam`, `gesture` (début et fin d'automation), `loadPreset`, `setPref`, `setUi`, `license`… Les événements `params` (C++ → JS) et `fb` (télémétrie à environ 25 Hz pour les animations) arrivent par `window.__JUCE__.backend`.
  - Le JS a un **mode aperçu** (sans `__JUCE__`) qui simule les données : le même `index.html` sert de viewer dans un navigateur.
- **Paramètres** : `AudioProcessorValueTreeState`, identifiants stables (ne jamais renommer un ID publié). Les préférences d'interface sont sauvegardées dans l'état.
- **Moteur DSP** dans `source/engine/` **sans JUCE**, pour être testable seul (g++ ou MSVC). Le processeur JUCE ne fait que relier les paramètres au moteur.
- **Codes** : fabricant `Rmlb`. Chaque plugin a son `PLUGIN_CODE` sur 4 lettres (unique, ne jamais le changer après publication). `BUNDLE_ID com.roomlabsaudio.<nom>`.

### Structure type d'un plugin (exemple : `siflor-dsr/`)
```
siflor-dsr/
  CMakeLists.txt            # juce_add_plugin + cible de test sans JUCE
  licensing.json            # Moonbase (enabled:false pour l'instant)
  source/PluginProcessor.*  # paramètres, presets, état, latence
  source/PluginEditor.*     # WebView + fonctions natives + télémétrie
  source/engine/*.h/.cpp    # DSP pur C++ + Presets.h
  tests/EngineTest.cpp      # vérificateur anti-bug / anti-clipping → RAPPORT-TESTS.md
  ui/index.html, ui/assets/ # interface (fonctionne aussi seule comme aperçu)
  installer/windows/*.iss   # Inno Setup (+ .ico, wizard.bmp)
  installer/macos/build_dmg.sh
  docs/LICENCE.txt, docs/LISEZ-MOI.txt
  tools/                    # scripts Python (conversion d'assets, génération de presets…)
.github/workflows/siflor-dsr.yml
```

### Compiler en local
```bash
# Tests moteur seuls (rapide, sans JUCE)
g++ -std=c++20 -O2 -Isource tests/EngineTest.cpp source/engine/SiflorEngine.cpp -o EngineTest && ./EngineTest RAPPORT-TESTS.md

# Windows (Visual Studio 2022)
cmake -B build -A x64 -DJUCE_WEBVIEW2_PACKAGE_LOCATION="<dossier nuget contenant Microsoft.Web.WebView2>"
cmake --build build --config Release --target SiflorDSR_VST3 SiflorDSR_Standalone SiflorEngineTest

# macOS
cmake -B build -G Xcode -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
cmake --build build --config Release --target SiflorDSR_VST3 SiflorDSR_AU SiflorDSR_Standalone
```

### Compilation GitHub (CI)
Un workflow par plugin dans `.github/workflows/<plugin>.yml`. Il se lance à chaque push dans le dossier du plugin, dans `common/licensing/**` ou dans son workflow, et peut aussi être lancé à la main (`workflow_dispatch`).
- **Windows** : NuGet WebView2 → cmake → tests moteur → pluginval 7 → Inno Setup (`choco install innosetup`) → release GitHub (pré-release) avec `.exe` + `RAPPORT-TESTS.md`.
- **macOS** : Xcode universel → auval + pluginval 7 (AU et VST3) → `build_dmg.sh` (pkg + dmg) → `.dmg` + `RAPPORT-MAC.md` ajoutés à la même release.
- **Tag de release** : `<prefixe>-v<version>`. La version est lue dans `project(... VERSION x.y.z ...)` de `CMakeLists.txt` : **changer la version = nouvelle release**.

### Créer un nouveau plugin (méthode utilisée pour SIFLOR)
1. Copier un plugin proche : **bruce-lay** ou **siflor-dsr** pour un effet, **smoke** ou **soupe-ouselem** pour un instrument. Renommer les identifiants (classes, cible, `PLUGIN_CODE` neuf, `BUNDLE_ID`, nouveau GUID Inno Setup, préfixe du tag).
2. Écrire le DSP dans `source/engine/`, puis les tests dans `tests/EngineTest.cpp`, et les faire passer en local.
3. Faire l'interface dans `ui/index.html` avec les assets de Ghislain et son mode aperçu. Faire valider l'aperçu.
4. Copier et adapter le workflow, pousser, attendre le vert, donner les liens de la release.

---

## 4. Modules communs (`common/`)

- `common/brand/` : logos officiels (Prestige, éprouvette, fiole). `rl_eprouvette_mask.png` sert dans les interfaces.
- `common/licensing/` : licence Moonbase partagée (`RLLicense.h/.cpp`, `RoomLabsLicensing.cmake`, `rl_license_ui.js`). Chaque plugin a un `licensing.json` :
  ```json
  { "enabled": false, "endpoint": "", "productId": "", "publicKeyFile": "moonbase_public_key.pem",
    "maxDevices": 3, "graceDays": 14, "checkIntervalHours": 24, "offline": true, "trialDays": 0 }
  ```
  Pour activer : créer le produit dans Moonbase (3 ordinateurs), remplir `endpoint` et `productId`, déposer la clé **publique** PEM, mettre `enabled: true` et recompiler. **Jamais de clé secrète dans le dépôt.** Aucun appel réseau sur le thread audio.

---

## 5. Liste des plugins

### Dans le dépôt `Donmojaego/RoomLabs`

| Plugin | Type | Dossier · workflow | Version | Dernière release |
|---|---|---|---|---|
| **SIFLOR** (de-esser voix ; skins Martin-pêcheur, Canari, Volière, Aigle royal = mode haute précision) | Effet | `siflor-dsr/` · `siflor-dsr.yml` | 0.2.1 | https://github.com/Donmojaego/RoomLabs/releases/tag/siflordsr-v0.2.1 |
| **Shake It** (basse 808 / samples, danseuses animées) | Instrument | `shake-it/` · `shake-it.yml` | 0.4.1 | https://github.com/Donmojaego/RoomLabs/releases/tag/shake-it-v0.4.1 |
| **Smoke** (keys, rhodes, synthés, pads, fumée animée) | Instrument | `smoke/` · `smoke.yml` | 0.2.2 | https://github.com/Donmojaego/RoomLabs/releases/tag/smoke-v0.2.2 |
| **Ma Petite Soupe Ouselem / Mon petit ramen** (96 samples, arpège) | Instrument | `soupe-ouselem/` · `soupe-ouselem.yml` | 0.3.0 | https://github.com/Donmojaego/RoomLabs/releases/tag/soupe-ouselem-v0.3.0 |
| **Bruce Lay** (delay 8 taps) | Effet | `bruce-lay/` · `bruce-lay.yml` | 0.1.1 | https://github.com/Donmojaego/RoomLabs/releases/tag/brucelay-v0.1.1 |
| **7Reverb + suite** (réverbe, Rack, Noise, Surgical, Audio-to-MIDI, Loop Remix Lab) | Effets | `suite/` · `suite.yml` | 0.7.0 | https://github.com/Donmojaego/RoomLabs/releases/tag/suite-v0.7.0 |
| **EQ7** (égaliseur, points déplaçables) | Effet | `eq7/` · `eq7.yml` | 0.1.1 | https://github.com/Donmojaego/RoomLabs/releases/tag/eq7-v0.1.1 |
| **L7 / L701** (limiteurs) | Effets | `limiters/` · `limiters.yml` | 0.1.0 | https://github.com/Donmojaego/RoomLabs/releases/tag/limiters-v0.1.0 |
| **Candy Shop** | Instrument | `candy-shop/` · `candy-shop.yml` | 0.1.2 | https://github.com/Donmojaego/RoomLabs/releases/tag/candy-shop-v0.1.2 |
| **Windup Dogs** | Instrument | `windup-dogs/` · `windup-dogs.yml` | 0.1.1 | https://github.com/Donmojaego/RoomLabs/releases/tag/windup-dogs-v0.1.1 |
| **Kaleidoscope** (+ banques « Fonds » et « Instruments ») | Instrument | `kaleidoscope/` · `kaleidoscope.yml`, `kaleidoscope-instruments.yml` | 0.3.0 | https://github.com/Donmojaego/RoomLabs/releases/tag/kaleidoscope-v0.3.0 |
| **LOOPY** (boucles, téléchargées à l'installation) | Instrument | `loopy/` · `loopy.yml` | 0.2.0 | https://github.com/Donmojaego/RoomLabs/releases/tag/loopy-v0.2.0 |
| **African Riddim** | Instrument | `african-riddim/` · `african-riddim.yml` | 0.3.1 | https://github.com/Donmojaego/RoomLabs/releases/tag/african-riddim-v0.3.1 |
| **Chop & Screw** (chopped and screwed, façade Lowrider) | Effet | `chop-and-screw/` · `chop-and-screw.yml` | 0.2.0 | tag `chop-and-screw-v0.2.0-build-N` |
| **X-Ray Crystalizer** (écho granulaire inversé, façon Crystallizer / Reverse Shift) | Effet | `xray-crystalizer/` · `xray-crystalizer.yml` | 0.1.0 | tag `xray-crystalizer-v0.1.0-build-N` |
| **Lips Gloss** (hauteur/formants, Transpose · Harmonic · Robotic, MIDI, drive) | Effet | `lips-gloss/` · `lips-gloss.yml` | 0.1.0 | tag `lips-gloss-v0.1.0-build-N` |
| **Burger Tronic** (synthé hybride 4 couches, burger qui s'ouvre, recette pain/viande/garnitures) | Instrument | `burger-tronic/` · `burger-tronic.yml` | 0.1.0 | tag `burgertronic-v0.1.0` |

Toutes les releases : https://github.com/Donmojaego/RoomLabs/releases · Compilations : https://github.com/Donmojaego/RoomLabs/actions

### Dans des dépôts séparés

| Plugin | Dépôt | Dernière release |
|---|---|---|
| **Kaméhaméha** (presets de synthé à partir d'un sample) | https://github.com/Donmojaego/kamehamehaRoomlabsaudio (public) | https://github.com/Donmojaego/kamehamehaRoomlabsaudio/releases/tag/v0.4.0 |
| **Tortue Génial** (sample player) | https://github.com/Donmojaego/Nom-tortue-genial (public) | https://github.com/Donmojaego/Nom-tortue-genial/releases/tag/v0.5.0 |
| **Durum Labs** (instrument en forme de durum) | https://github.com/Donmojaego/durumlabs (privé) | — |
| **The Big Don** (mastering) | https://github.com/Donmojaego/the-big-don (privé) | pas de release |
| Ancienne version de Shake It | https://github.com/Donmojaego/shakeit (privé, remplacé par `RoomLabs/shake-it`) | — |

---

## 6. Ce qui reste à faire (priorités connues)

- **SIFLOR** :
  - Afficher clairement la bande de fréquences travaillée et rendre sa **largeur réglable**.
  - Petit bouton rond **FOCUS 2** en bas à droite de l'oiseau : second creux étroit avec les mêmes réglages.
  - Renommer les fichiers d'installation « SiflorDSR-* » en « SIFLOR-* ».
- **Smoke** :
  - Le bouton LAYOUT devient **SKIN**, sans le nom de la couleur à côté.
  - Panneau Combinaisons (accords par note ou en progression, 60 progressions, Synchro DAW).
  - Clignement des yeux et teintes des yeux.
- **Soupe** : la cuillère dans le bol de ramen.
- **Candy Shop / Windup Dogs** : master −3 dB.
- **Logo éprouvette** sur 7Reverb et L7/L701 à leur prochaine version.
- **Suite** : le Rack doit héberger les interfaces complètes.
- **AAX** et activation de **Moonbase** quand les comptes seront prêts.

Le suivi détaillé de chaque plugin se trouve dans les docs du projet Claude « ROOMLABSAUDIO source » (`claude/suivi-<plugin>.md`, `claude/regles-communes.md`, `claude/protocole-validation.md`).


## Publication automatique des compilations

Pour les plugins traités dans Codex, mettre à jour ce dépôt avec les sources, les ressources nécessaires au build et le workflow de validation.

Sur main, publier automatiquement une préversion GitHub après chaque compilation de livraison validée déclenchée par une mise à jour des sources. Joindre les installeurs et les rapports au commit compilé, puis mettre le lien de release dans le chat « Compilation » lorsque ce chat est accessible.

Assembler chaque interface d’après la référence visuelle propre au plugin et à sa variante. Vérifier le cadrage, les proportions, le calage des calques et la correspondance entre les commandes visibles et leurs paramètres. Examiner un rendu de chaque variante au format du plugin avant le build. Pour un élément mobile, contrôler aussi sa position au repos et ses limites de mouvement. Conserver les visuels Room Labs fournis et retoucher les éléments qui nécessitent un ajustement.

## Exigences de validation et d’assemblage applicables aux nouvelles livraisons

Exécuter pluginval au niveau de rigueur 7 minimum et conserver ses logs. Vérifier le son et les performances avec des tests adaptés au traitement, comprenant 44,1/48/96 kHz, plusieurs tailles de bloc, la restauration de session, l’automation et la charge CPU. Distinguer une validation automatisée d’une écoute en situation réelle. Documenter les résultats mesurés et les limites du build livré.

Assembler chaque interface d’après la référence de sa variante. Vérifier le cadrage, les proportions, le calage des calques et la correspondance entre commandes et paramètres sur un rendu à taille réelle. Si une pièce utile manque ou pixellise, la produire à la définition nécessaire à partir de la maquette. Détourer séparément les pièces mobiles et caler leurs points de pivot.

## Optimisation permanente des plugins JUCE

- Traiter un plugin à la fois, à sa création ou à sa prochaine mise à jour. Obtenir l'accord de Room Labs avant toute modification globale. Préserver la netteté et les animations utiles en priorité.
- Charger les images une seule fois dans des membres de l'éditeur ou du composant. Cache par taille et échelle d'affichage, hors de `paint()`. Employer `juce::Graphics::highResamplingQuality` pour les dessins mis à l'échelle. Embarquer des ressources dimensionnées pour le rendu réel et le HiDPI. Conserver les masters hors du binaire si leur définition dépasse les besoins du rendu.
- Utiliser un `juce::Timer` contrôlé par `isShowing()`, avec arrêt quand l'éditeur est masqué et une cadence de 20 à 30 Hz pour les animations de fond. Éviter `AnimatedAppComponent`. Marquer opaques les composants qui peignent tout leur fond. Éviter les rafraîchissements lorsque le contenu est stable.
- Appliquer `setResizeLimits` et borner la taille d'ouverture à la zone utile de l'écran. Viser environ 1024 × 768 ou 1280 × 720, avec un maximum de 1920 × 1080 pour un plugin généraliste et jusqu'à 2560 × 1440 ou 3840 × 2160 pour un instrument ou un visualiseur complexe.
- Placer `juce::ScopedNoDenormals` en tête de `processBlock()`. Préallouer les buffers dans `prepareToPlay()`. Éviter allocations, verrous, I/O et appels système dans le callback. Pour une FFT audio, dimensionner en puissance de deux et conserver l'objet FFT pour tous les blocs.
- Pour chaque mise à jour, relever les écarts avec fichier et ligne, expliquer les corrections, vérifier les rendus et distinguer les gains attendus des gains mesurés. Si possible, comparer deux ou trois instances dans un DAW, fenêtres ouvertes et masquées, dans les mêmes conditions.
