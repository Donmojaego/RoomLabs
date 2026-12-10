# Chop & Screw 0.1.0

Effet vocal Room Labs Audio. Trois façades avec commandes de hauteur, de formants et de mixage communes. Le Lowrider reprend la carrosserie et les roues séparées du pack fourni. X-Ray présente le profil vocal radiographique et des valeurs en direct. Les deux états de Lip Sync réagissent au niveau de sortie.

- **En lecture dans le DAW**, la hauteur et le formant se règlent de façon indépendante. Le nombre de trames reste constant et le chemin sec est retardé de la latence déclarée.
- **À l’export WAV**, décocher « Garder la durée » pour produire un fichier de 50 à 200 % de la durée originale. L’export accepte le WAV mono ou stéréo, de 8 à 192 kHz et jusqu’à 3 minutes.
- **Lowrider** affiche le saut hydraulique sur commande. Le mouvement des roues et de la caisse est indépendant du traitement audio.

Ouvrir [l’aperçu HTML](ui/index.html) pour examiner les décors. Le mode navigateur présente les commandes et l’animation.

Le moteur peut être compilé seul avec `-DCHOP_ENGINE_ONLY=ON`. Les rapports sont produits dans le répertoire de compilation. Les nuances sur voix enregistrée et les essais dans le DAW nécessitent une écoute.

Les visuels intégrés `ui/assets/XRay_Profil.png`, `LipSync_Laque.png` et `LipSync_Fermee.png` ont été préparés avec ImageGen d’après la planche fournie. Les demandes décrivaient respectivement un profil radiographique cyan sur grille, des lèvres laquées rouges ouvertes et la pose fermée correspondante.
