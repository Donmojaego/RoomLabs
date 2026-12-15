# Surgical EQ 12-Band

Égaliseur Room Labs Audio / ToonToy à douze bandes indépendantes. Les filtres cloche proposent le gain, le Q et une réduction dynamique liée en stéréo. Les passe-haut et passe-bas proposent une pente de 12 à 96 dB/oct. L'analyseur affiche le signal avant ou après traitement.

Cliquez sur une diode pour sélectionner la bande à régler. Glissez un point du graphique horizontalement pour régler la fréquence et verticalement pour régler le gain d'une cloche. Solo permet d'écouter le traitement de la bande sélectionnée. Le Bypass en haut de la fenêtre agit sur l'ensemble du plugin.

Les quatre façades sont tirées des planches Room Labs. `art/layout.json` donne les coordonnées des découpes pour chaque variante.

Pour les vérifications locales, compilez `EngineTest`, puis exécutez CTest. Le test vérifie la réponse plate, le gain au centre d'une cloche, la coupure du filtre 96 dB/oct et la réduction stéréo à 44,1, 48 et 96 kHz. L'option CMake `RENDER_SKINS` ajoute l'outil d'aperçu natif.
