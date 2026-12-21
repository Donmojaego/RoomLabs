# Audio to MIDI

Insérer le plugin sur une piste audio et router sa sortie MIDI vers un instrument. Le bouton Capture enregistre les événements reconnus pour l’export .mid. Le piano roll et la forme d’onde partagent les huit dernières secondes de l’horloge audio du plugin.

- **Mélodie** suit une ligne monophonique avec YIN.
- **Accords** suit plusieurs notes simultanées. Le moteur estime les fondamentales par spectre, atténue les harmoniques compatibles avec une fondamentale plus forte, puis compare les classes de notes actives à des formes d’accord. La sortie MIDI conserve les notes détectées, y compris si aucun nom d’accord ne correspond.
- **Batterie** classe les attaques en grosse caisse, caisse claire et charley.

Le mode Accords vise une piste harmonique identifiable, comme du piano ou de la guitare. Son analyse observe une fenêtre d’environ 170 à 186 ms à 44,1–96 kHz, à laquelle s’ajoutent la confirmation réglée par Durée min et le pas d’analyse. La transcription séparée de la mélodie et de l’accompagnement d’un mix complet reste à intégrer et à mesurer sur des enregistrements.

## Modèles et licences

Le moteur actuel utilise du DSP Room Labs. Aucun poids, extrait audio d’entraînement ou enregistrement tiers n’est embarqué dans cette mise à jour.

- Basic Pitch est un candidat pour la transcription polyphonique de pistes isolées. Le dépôt et le modèle publié par Spotify indiquent Apache-2.0. [Code et licence](https://github.com/spotify/basic-pitch/blob/main/LICENSE) · [Modèle](https://huggingface.co/spotify/basic-pitch)
- Demucs peut servir à séparer les sources en amont d’une transcription hors ligne. Le dépôt officiel et l’exporteur StemSplit indiquent MIT. Le fichier de poids précis et les notices doivent être documentés avant intégration. [Demucs](https://github.com/facebookresearch/demucs) · [Exporteur](https://github.com/StemSplit/demucs-onnx)
- Dettato indique Apache-2.0 pour le code et les poids et signale des conditions non commerciales pour certaines données d’entraînement de son regroupement et de sa batterie. Les modules concernés restent hors de l’intégration tant que leurs conditions ne sont pas clarifiées. [Dettato](https://github.com/kobimusic/dettato)
- Le code de NeuralNote indique Apache-2.0. Les poids MuScriptor utilisés par NeuralNote v2 portent la mention CC BY-NC 4.0 et sont exclus d’une distribution commerciale. [NeuralNote](https://neuralnote.co/)
- Spleeter est une autre piste de séparation avec un code MIT. CREPE cible le suivi de hauteur d’une ligne seule. [Spleeter](https://github.com/deezer/spleeter) · [CREPE](https://github.com/marl/crepe)
