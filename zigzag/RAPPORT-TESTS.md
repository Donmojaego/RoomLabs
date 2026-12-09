# ZigZag — essais du moteur à 48 kHz

- [OK] Division synchronisée à 120 BPM en 4/4
- [OK] Division synchronisée à 120 BPM en 4/4
- [OK] Division synchronisée à 120 BPM en 4/4
- [OK] Division synchronisée à 120 BPM en 4/4
- [OK] Division synchronisée à 120 BPM en 4/4
- [OK] Division synchronisée à 120 BPM en 4/4
- [OK] Mesure 5/8
- [OK] Durée fixe 0,5 s
- [OK] Tempo continu, saut, arrêt de la synchro et poursuite en temps libre
- [OK] Inversion des canaux et arrêt de l’orbite au terme d’une répétition
- [OK] Recalage au passage de mesure à l’intérieur d’un bloc

## Auto Pan

- [OK] Stéréo, rendu identique pour 1, 61, 256 et 4096 échantillons
- [OK] Niveaux finis, crête ≤ −1 dBFS, DC ≤ −60 dBFS et transitions continues
- [OK] Mono vers stéréo, rendu identique pour 1, 61, 256 et 4096 échantillons
- [OK] Niveaux finis, crête ≤ −1 dBFS, DC ≤ −60 dBFS et transitions continues

## Ping-Pong

- [OK] Stéréo, rendu identique pour 1, 61, 256 et 4096 échantillons
- [OK] Niveaux finis, crête ≤ −1 dBFS, DC ≤ −60 dBFS et transitions continues
- [OK] Mono vers stéréo, rendu identique pour 1, 61, 256 et 4096 échantillons
- [OK] Niveaux finis, crête ≤ −1 dBFS, DC ≤ −60 dBFS et transitions continues

## ZigZag

- [OK] Stéréo, rendu identique pour 1, 61, 256 et 4096 échantillons
- [OK] Niveaux finis, crête ≤ −1 dBFS, DC ≤ −60 dBFS et transitions continues
- [OK] Mono vers stéréo, rendu identique pour 1, 61, 256 et 4096 échantillons
- [OK] Niveaux finis, crête ≤ −1 dBFS, DC ≤ −60 dBFS et transitions continues

## Aléatoire

- [OK] Stéréo, rendu identique pour 1, 61, 256 et 4096 échantillons
- [OK] Niveaux finis, crête ≤ −1 dBFS, DC ≤ −60 dBFS et transitions continues
- [OK] Mono vers stéréo, rendu identique pour 1, 61, 256 et 4096 échantillons
- [OK] Niveaux finis, crête ≤ −1 dBFS, DC ≤ −60 dBFS et transitions continues

## Orbite 180°

- [OK] Stéréo, rendu identique pour 1, 61, 256 et 4096 échantillons
- [OK] Niveaux finis, crête ≤ −1 dBFS, DC ≤ −60 dBFS et transitions continues
- [OK] Mono vers stéréo, rendu identique pour 1, 61, 256 et 4096 échantillons
- [OK] Niveaux finis, crête ≤ −1 dBFS, DC ≤ −60 dBFS et transitions continues

## Orbite 360°

- [OK] Stéréo, rendu identique pour 1, 61, 256 et 4096 échantillons
- [OK] Niveaux finis, crête ≤ −1 dBFS, DC ≤ −60 dBFS et transitions continues
- [OK] Mono vers stéréo, rendu identique pour 1, 61, 256 et 4096 échantillons
- [OK] Niveaux finis, crête ≤ −1 dBFS, DC ≤ −60 dBFS et transitions continues
- [OK] Écart RMS ≤ 3 dB entre modes par défaut (signal stéréo)
- [OK] Continuité pendant changement de mode, phase et bypass
- [OK] Une autre graine change la séquence aléatoire

## Validation Windows x64

- [OK] Compilation Release de ZigZag VST3 et Standalone avec MSVC 19.44.
- [OK] pluginval niveau 7 sur le VST3 Windows, sortie SUCCESS.
- [À tester] Essai dans le DAW.
