# Tune 7

Effet mono ou stéréo pour voix monophonique. Détection YIN puis déplacement de hauteur par deux lectures interpolées et synchronisées sur la période estimée. Le moteur annonce 43 ms de latence au DAW et aligne le signal direct et le bypass. La gamme personnalisée se règle sur les 12 notes, relativement à la tonique. Correction règle l'écart vers la cible, Mix dose le signal corrigé, et Humanize conserve une partie de l'écart sur les notes stables. Le formant indépendant est absent de cette version.

Les finitions Palladium, Ember et Iris utilisent les contrôles originaux de GenerateArt.ps1. Les PNG embarqués font 768 px. Pour générer les masters RGBA, exécuter `./GenerateArt.ps1 -Size 6000 -Destination <dossier>`. Les graduations et l'affichage sont dessinés par le plugin.

Le code et les visuels Room Labs Audio relèvent de la licence propriétaire du dépôt. JUCE 8.0.15 est la seule dépendance SDK directe. La licence commerciale JUCE correspondant à la distribution propriétaire doit être confirmée avant publication des binaires. Aucune clé de licence n'est stockée ici.
