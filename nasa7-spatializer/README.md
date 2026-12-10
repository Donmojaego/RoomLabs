# NASA7 Spatializer 0.1.0

Spatialiseur stéréo avec cinq trajectoires et trois panneaux. Le nom NASA7 Spatializer est repris du brief du pack. Les habillages Mission Control, Deep Space et Orbit Radar suivent les proportions du triptyque de référence et reprennent les fonds et commandes fournis.

Ouvrir [l’aperçu interactif](ui/index.html). En mode plugin, la phase et la position affichées viennent du moteur audio. La largeur règle la proportion latérale du signal stéréo et l’ampleur du déplacement. La profondeur atténue progressivement le trajet lointain, jusqu’à 16 % d’amplitude, et comprime l’axe vertical du dessin. La rotation de vue intervient uniquement dans l’affichage.

Le panoramique mono suit une loi à puissance constante. Le traitement stéréo utilise une matrice milieu-côté et une compensation des crêtes de la matrice. L’orbite 360° est une rotation panoramique stéréo. Le moteur de cette version utilise deux canaux et le projet ne distribue pas de HRTF.

Le moteur peut être compilé seul avec `-DNASA7_ENGINE_ONLY=ON`. Les installateurs Windows et macOS universel sont produits par GitHub Actions après les tests DSP et la validation des formats.
