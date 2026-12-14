# Room Labs Audio

Afficher le logo officiel éprouvette `common/brand/rl_eprouvette_mask.png` dans chaque façade de plugin, teinté selon la variante et accompagné du texte « ROOM LABS AUDIO » en bas à droite. Vérifier sa présence sur les aperçus avant compilation.

Pour les plugins audio créés dans ce projet, tenir le dépôt GitHub `Donmojaego/RoomLabs` à jour avec les sources, les ressources nécessaires à la compilation et le workflow de validation du plugin.

Après chaque compilation de livraison réussie, publier une préversion GitHub associée au commit compilé. Y joindre les installateurs et les rapports disponibles, avec le nom du plugin, sa version, les formats, les plateformes et le résultat des validations. Donner les liens dans le chat « Compilation » lorsque ce chat est accessible.

Utiliser GitHub Actions pour publier automatiquement les compilations validées déclenchées par une mise à jour des sources sur `main`. Pour les autres plugins, appliquer la même règle dans leur workflow lorsque le projet est créé ou modifié ici.

Assembler chaque interface d’après la référence visuelle propre au plugin et à sa variante. Vérifier le cadrage, les proportions, le calage des calques et la correspondance entre les commandes visibles et leurs paramètres. Examiner un rendu de chaque variante au format du plugin avant le build. Pour un élément mobile, contrôler aussi sa position au repos et ses limites de mouvement. Conserver les visuels Room Labs fournis et retoucher les éléments qui nécessitent un ajustement.

Quand une pièce utile manque ou pixellise à la taille prévue, produire un asset à la définition nécessaire à partir de la maquette. Vérifier son cadrage, sa matière et son éclairage. Détourer séparément les pièces mobiles et caler leurs points de pivot. Contrôler que chaque commande, axe, graduation et voyant fonctionnel de la maquette correspond à son état audio dans le plugin.

Pour toute livraison de plugin audio, exécuter pluginval au niveau de rigueur 7 minimum et conserver ses logs. Vérifier le son et les performances avec des tests adaptés au traitement, comprenant 44,1/48/96 kHz, plusieurs tailles de bloc, la restauration de session, l’automation et la charge CPU. Distinguer une validation automatisée d’une écoute en situation réelle. Documenter les résultats mesurés et les limites du build livré.
