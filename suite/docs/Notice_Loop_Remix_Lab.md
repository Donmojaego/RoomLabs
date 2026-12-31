# Notice Utilisateur — Loop Remix Lab (Room Labs Audio)

**Version :** Suite Room Labs (`vst/loop_remix_lab`)  
**Format :** VST3 / Standalone (traitement stéréo ou mono en temps réel synchronisé au tempo de l'hôte)

---

## 1. Présentation générale

**Loop Remix Lab** est un remixeur rythmique en temps réel calé sur le tempo de votre DAW (station audio numérique).  
Il découpe continuellement la boucle audio entrante en **16 pas** d'une **double-croche (`1/16`) chacun** (soit 1 mesure complète en 4/4) et applique un effet choisi sur chaque pas, avec une transition lissée de **3 ms** entre deux pas pour éviter tout clic ou craquement.

> **Important :** Quand tous les pas sont réglés sur `—` (`Thru`), **le son traverse le plugin intact** (hors réglages de filtre, niveau de sortie ou LFO si leur profondeur > 0 %).

---

## 2. Vue d'ensemble des zones de l'interface

1. **Barre supérieure (`HEADER`)** :
   - **Sélecteur de thème (pilule à gauche des icônes)** : bascule entre les 3 habillages visuels (**Vert**, **Studio**, **Pocket**).
   - **Bouton `i` (Aide)** : affiche ou masque l'infobulle explicative intégrée du plugin.
   - **Bouton thème/contraste (roue/soleil)** et **réglages d'affichage / zoom** via les raccourcis de la barre Room Labs.
2. **Générateur de motifs (en haut sous le titre)** :
   - **`STYLE`** : choisit l'un des **12 styles de remix** (*Glitch, Stutter, Tape, Dub, Lo-Fi, Trap Roll, Reverse, Scratch, Gate, Ambient, Chaos, Minimal*).
   - **`VARIATION`** : génère aléatoirement un nouveau motif de 16 pas adapté aux probabilités du style sélectionné (les temps forts 1, 5, 9 et 13 restent statistiquement plus souvent intacts pour préserver le groove).
   - **`EFFACER`** : remet instantanément les 16 pas sur `—` (*son intact*).
   - **`DENSITÉ`** (`0 %` à `100 %`) : règle la proportion de pas qui recevront un effet lors d'un clic sur `VARIATION`.
3. **Séquenceur `MOTIF` (16 pas)** :
   - Affiche les pas **1 à 16** ainsi que le pas en cours de lecture en surbrillance.
   - **Clic gauche sur un pas** : ouvre le menu des 16 effets disponibles pour ce pas.
   - **Clic droit sur un pas** : remet immédiatement ce pas à zéro (`—`).
4. **Écran `SORTIE`** :
   - Affiche l'enveloppe de sortie en temps réel et les courbes des deux modulateurs : **LFO 1 (ligne pleine)** et **LFO 2 (ligne pointillée)**.
5. **Section Master (en bas à gauche)** :
   - **`FILTRE`** (`20 Hz` à `20.0 kHz`) : fréquence de coupure du filtre passe-bas résonant.
   - **`RÉSO`** (`0 %` à `100 %`) : résonance du filtre passe-bas.
   - **`MIX`** (`0 %` à `100 %`) : mélange parallèle entre le signal d'origine (sec) et le signal remixé.
   - **`SORTIE`** (`-24.0 dB` à `+6.0 dB`, `0.0 dB` par défaut) : volume général en sortie du plugin.
6. **Section Modulation (`LFO 1` et `LFO 2`, en bas à droite)** :
   - **`FORME`** : *Sinus, Triangle, Scie, Carré, Aléatoire*.
   - **`VITESSE`** (synchronisée au tempo) : *4 mesures, 2 mesures, 1 mesure, 1/2, 1/4, 1/8, 1/16*.
   - **`CIBLE`** : paramètre modulé (*Filtre, Volume, Pan, Crush, Ring, Résonance*).
   - **`PROF.`** (`0 %` à `100 %`) : profondeur de modulation appliquée par ce LFO.

---

## 3. Catalogue des 16 effets par pas (`MOTIF`)

| Code grille | Nom complet | Effet sur le signal pendant la double-croche |
|---|---|---|
| `·` | **— (Thru)** | Laisse passer le son d'origine sans effet temporel. |
| `RPT` | **REPEAT** | Répète en boucle le premier quart du pas (bégaiement rapide). |
| `ROL` | **ROLL** | Répète très rapidement le premier huitième du pas (roulement). |
| `REV` | **REVERSE** | Lit à l'envers l'audio précédant le début du pas. |
| `½` | **RALENTI** | Lit l'audio à demi-vitesse (octave inférieure / ralentissement). |
| `STOP` | **TAPE STOP** | Décélère progressivement la lecture façon arrêt de bande vinyle/cassette. |
| `SCR` | **SCRATCH** | Module la position de lecture avant/arrière comme un scratch rapide. |
| `GATE` | **GATE** | Découpe le pas en deux impulsions (ouverture/fermeture). |
| `MUTE` | **MUTE** | Coupe totalement le signal sur ce pas (silence rythmique). |
| `CRSH` | **CRUSH** | Réduit la résolution et la fréquence d'échantillonnage (lo-fi / bitcrush). |
| `FLT` | **FILTRE** | Déclenche un balayage descendant du filtre passe-bas sur le pas. |
| `RING` | **RING** | Applique une modulation en anneau (180 Hz) métallique. |
| `ECHO` | **ÉCHO** | Ajoute une répétition décalée à 3/4 de pas (`+55 %`). |
| `PAN` | **PAN** | Alterne rapidement le signal entre gauche et droite. |
| `+12` | **PITCH +12** | Lit le segment à double vitesse (+1 octave / +12 demi-tons). |
| `DRFT` | **DRIFT** | Léger flottement de bande/vitesse sur la durée du pas. |

---

## 4. Prise en main rapide (exemple pas à pas sur une boucle de batterie ou synthé)

1. Insérez **Loop Remix Lab** sur une piste audio ou un bus de boucle et **lancez la lecture** dans votre DAW pour que la grille reste calée au tempo (BPM et position PPQ de l'hôte).
2. Réglez **`DENSITÉ`** autour de **35 % – 50 %** pour obtenir un remix aéré qui reste musical.
3. Sélectionnez un **`STYLE`** (par exemple **Glitch**, **Tape** ou **Trap Roll**) puis cliquez sur **`VARIATION`** jusqu'à trouver un motif inspirant.
4. Ajustez manuellement un pas si besoin : **clic gauche** pour choisir un effet précis (ex. `STOP` sur le pas 16 pour conclure la mesure) ou **clic droit** pour nettoyer un pas surchargé (`·`).
5. Ajoutez du mouvement avec **`LFO 1`** : laissez **FORME = Sinus**, **VITESSE = 1/2**, **CIBLE = Filtre**, et montez **`PROF.`** vers **30 % – 40 %** tout en baissant légèrement **`FILTRE`** (`2 kHz – 6 kHz`) pour faire respirer le motif.
6. Dosez **`MIX`** (ex. `70 % – 100 %`) et ajustez **`SORTIE`** si le rendu semble plus fort ou plus faible que le signal original.

---

## 5. Sauvegarde, rappel DAW et limites actuelles à connaître

- **Sauvegarde et rappel (`DAW State`)** : tous les pas (`s0`..`s15`), le `STYLE`, `DENSITÉ`, `FILTRE`, `RÉSO`, `MIX`, `SORTIE`, les réglages des `LFO 1` et `LFO 2`, ainsi que le thème sélectionné sont automatiquement sauvegardés et rappelés avec votre projet DAW.
- **Limites actuelles du plugin** :
  - **Pas d'import/export de fichiers WAV en interne** : *Loop Remix Lab* traite l'audio qui traverse la piste en temps réel ; il ne charge ni n'exporte de samples WAV depuis son interface.
  - **Pas de bouton Bypass dédié sur l'interface graphique** : pour contourner complètement le plugin, utilisez le **Bypass natif de votre DAW** ou réglez `MIX` à `0 %` / cliquez sur `EFFACER`.
  - **Synchronisation tempo** : en mode DAW, le séquenceur suit le BPM et la lecture de l'hôte.
