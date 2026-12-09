# SIFLOR — mode Aigle royal

## Ce que signifie Aigle royal

**Aigle royal est un mode de traitement haute précision**, sélectionnable dans le menu **Oiseau**. Ce choix n’est pas une simple variation de mascotte ou de couleurs. Lorsqu’il est activé, SIFLOR augmente la précision de l’analyse et de l’atténuation des sifflantes, avec une consommation CPU supérieure au mode standard.

Afficher près du choix **Aigle royal** le badge **MODE HAUTE PRÉCISION · CPU ÉLEVÉ**. L’aigle noir et or identifie ce mode. Les choix Martin-pêcheur, Canari et Volière restent des apparences associées au traitement standard.

## Comportement DSP demandé

- Analyser les sifflantes avec une résolution fréquentielle plus fine et un suivi plus précis de leur attaque.
- Utiliser un chevauchement d’analyse et un lissage adaptés pour suivre les événements courts sans atténuation hachée.
- Appliquer l’atténuation de façon sélective aux composantes sifflantes, en protégeant les voyelles, l’air et la présence de la voix.
- Conserver les commandes existantes Threshold, Range, Focus, Split, Wide, Spectral et Delta.
- L’augmentation de charge CPU doit venir du traitement haute précision réel. Ne pas simuler cette charge artificiellement.
- Afficher le statut du mode dans l’interface et maintenir une indication cohérente si le projet est rouvert dans l’hôte.
- Effectuer le DSP sur le fil audio sans allocation mémoire ni accès disque dans le callback. Si le traitement introduit de la latence, la communiquer à l’hôte pour compensation.

## Interface et organisation

- Garder la disposition de la maquette approuvée incluse en première page du PDF.
- Renommer le sélecteur **LAYOUT** en **OISEAU**.
- Dans le menu, proposer Martin-pêcheur, Canari, Volière et Aigle royal. Aigle royal est sélectionné et accompagné du badge haute précision / CPU élevé.
- Reprendre la palette claire ivoire, or ancien et brun. La texture de tapisserie est prévue pour l’arrière-plan à faible opacité, surtout sur les bords. Garder les zones des graphes calmes et lisibles.
- L’aigle dispose de deux images d’animation. Bec fermé au repos et bec ouvert pendant la détection. L’intensité du mouvement suit la réduction réelle, sans générer de son.
- Le petit sifflet accompagne la mesure d’atténuation. Vert pour faible réduction, ambre pour moyenne et rouge pour forte. Afficher aussi la valeur en dB.
- Les trois modes Peak, Wave et Deux lignes restent sélectionnables. Les graphes sont dessinés en temps réel par l’interface, à partir de données transmises sans bloquer le fil audio.

## Assets fournis

Tous les PNG d’interface sont en 1400 × 1400 px, fond transparent lorsque l’objet est isolé, avec métadonnées 300 dpi. Les sources SVG correspondantes sont également incluses. La texture de tapisserie est une tuile carrée opaque destinée à être appliquée en faible opacité. Les oiseaux des autres sélections sont inclus pour les miniatures du menu.

Le PDF contient la maquette complète en première page, puis un catalogue visuel. Les boutons sont présentés par planches de deux au maximum. Chaque PNG garde son propre fichier.

## Reconstruction avec Node

Depuis le dossier extrait, lancer `node build_package.mjs`. Le script Node utilise Sharp pour exporter les SVG et normaliser les images en 1400 × 1400 à 300 dpi, appelle Python/ReportLab pour le catalogue et crée le ZIP avec la commande système `zip`. Dépendances nécessaires : Node.js, `sharp`, Python 3, Pillow, ReportLab et `zip`.
