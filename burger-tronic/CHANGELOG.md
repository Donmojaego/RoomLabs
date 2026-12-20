# BURGER TRONIC — journal des modifications

## 0.1.1 (20/12/2026) — corrections macOS, retour au silence, animations économes

Référence fonctionnelle : version Windows 0.1.0. Aucun changement de design, de fonction ni de caractère sonore
(rendu comparé à la 0.1.0 sur les 83 presets sans grain vinyle ni souffle : écart ≤ −57 dB sous la crête, inaudible).

### P0 — bruit blanc, sons qui continuent, moteur toujours actif (causes réelles corrigées)
- **Bruit blanc aléatoire** : le chorus (Fromage) et le delay (Tomate) pouvaient lire une case mémoire juste après la fin
  de leur tampon (arrondi de la position de lecture). Le contenu de cette case dépend du système : souvent zéro sur Windows,
  n'importe quelle valeur sur Mac → craquements et souffle aléatoires. Lecture désormais toujours dans le tampon
  (calcul en double, index replié). Détecté par AddressSanitizer, couvert par un nouveau test (44,1 / 48 / 88,2 / 96 kHz).
- **Souffle granuleux avec Bite** : le drive anti-repliement (ADAA) soustrayait deux grands nombres voisins en précision
  simple ; calcul passé en double précision (même son, sans le grain parasite).
- **Bruit après le relâchement des notes** : le grain vinyle (Oignon frit) et le souffle (Oignon cru) continuaient
  environ 10 s après la dernière note ; ils s'éteignent maintenant en ~1 s avec la fin des notes.
- **Moteur actif en permanence** : après la dernière note, les queues descendaient vers zéro sans jamais l'atteindre
  (calcul permanent). Quand plus aucune voix ne joue et que la sortie reste sous −100 dBFS pendant 3 s (plus long que
  l'écho le plus long), le moteur vide ses effets et s'endort : vrai zéro, réveil immédiat à la note suivante.
  Instance silencieuse : 2,3 % → 0,18 % d'un cœur.
- **Notes bloquées dans le DAW** : pendant le bypass, les Note Off étaient perdus (le plugin ne recevait plus le MIDI) →
  notes coincées au retour. Le bypass relâche maintenant les notes, laisse passer les Note Off / All Notes Off et fait
  un fondu de 20 ms (entrée et sortie, sans clic). Le « reset » de l'hôte (Logic : stop / déplacement de la tête de
  lecture) relâche aussi les notes.
- Sécurité : stutter Chicken et LFO synchronisé restent valides même si l'hôte donne une position de mesure négative.
- Réverbe : gains des lignes recalculés seulement quand la taille change.
- Les queues des presets (réverbe, delay, release) n'ont pas été raccourcies : mesurées, elles descendent toutes sous −60 dB
  en moins de 4,5 s.

### P2 — animations
- Boucle d'affichage à l'arrêt quand : rien ne joue, plugin en bypass, fenêtre cachée ou réduite (y compris quand FL Studio
  garde l'éditeur ouvert en arrière-plan). Reprise automatique à la réouverture ou à la note suivante.
- Vumètres et oscilloscope limités à 30 images/s ; seule l'ouverture du burger (850 ms) reste à pleine fluidité.
- La télémétrie C++ → interface n'envoie plus rien quand rien ne bouge. Le son n'est jamais interrompu.

### Installeur macOS
- AU, VST3 et application ne peuvent plus être « déplacés » par l'installeur vers une ancienne copie portant le même
  identifiant : chaque format va toujours à son chemin standard
  (/Library/Audio/Plug-Ins/VST3, /Library/Audio/Plug-Ins/Components, /Applications). Rafraîchissement du cache AU après installation.

### Vérifications ajoutées à chaque compilation
- Scénario « hôte Mac » sur 35 presets : décompte à position négative, blocs de 16 à 1024, 60 notes qui se chevauchent
  (vol de voix), pédale de sustain, pitch bend, All Notes Off → aucun NaN, jamais ≥ 0 dBFS, silence absolu ensuite.
- Tests moteur exécutés aussi sur Apple Silicon (arm64 natif) et Intel via Rosetta.
- Installation réelle du .pkg (deux fois, avec une ancienne copie présente ailleurs) : chemins, binaires universels,
  signature, auval sur l'AU installé ; pluginval niveau 7 sur VST3 et AU.

### Limites connues
- Signature : signature ad hoc seulement. La notarisation Apple demande un compte Apple Developer (99 $/an) ;
  en attendant, ouvrir le .pkg par clic droit > Ouvrir.
- Validation automatique ≠ écoute réelle : statut « À tester » jusqu'aux essais de Ghislain (FL Studio Mac, Logic, Mac mini M1).
