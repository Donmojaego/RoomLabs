# The Don

Processeur de mastering mono ou stéréo. La chaîne associe gains d'entrée et de sortie, EQ trois bandes, saturation Mojo suréchantillonnée avec clip indépendant, traitement Special Loudness, élargissement M/S et limiteur stéréo final.

- EQ à fréquences fixes 120 Hz, 1,35 kHz et 8,2 kHz. Les points sont déplaçables verticalement et la courbe correspond à la réponse des trois filtres.
- Le lookahead est de 4 ms. Le détecteur true peak 4 phases reprend celui du Maximiser M77. Les filtres EQ reprennent les biquads de la collection Room Labs. Le plafond inclut une marge interne de 0,28 dB.
- Les LUFS intégrés suivent la pondération K et les portes absolue et relative de BS.1770, avec une quantification de l'histogramme de 0,1 LU. Reset réinitialise LUFS intégrés et maximum true peak. Le scope et le radar suivent les mesures du signal.
- JUCE 8.0.15 est la seule dépendance SDK directe. La licence propriétaire du dépôt s'applique au code et aux ressources Room Labs Audio. Confirmer la couverture par la licence commerciale JUCE avant publication des binaires.
