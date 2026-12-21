# Rapport de tests moteur — The Holy Rack (Room Labs Audio)

- [OK] **Anti-clipping et limiteur <= -1 dBFS** — Crête mesurée = -1.00 dBFS (lin=0.89)
- [OK] **Protection NaN / Inf / Dénormaux / DC** — NaN/Inf/Denorm=NON, DC=-69.6 dBFS
- [OK] **Transitions lissées sans clic (bypass / mix / gain)** — Delta inter-échantillon max = 0.0173
- [OK] **Rendu identique multi-tailles de blocs et mono/stéréo** — Écart max tailles de bloc (1, 61, 256, 4096) & mono/stéréo = 0.000000e+00
- [OK] **Pentes Low Cut 12 / 24 / 48 / 96 dB/oct** — Atténuation à fc/2 : 12dB=-12.3 | 24dB=-24.1 | 48dB=-48.2 | 96dB=-96.3 dB
- [OK] **Alignement PDC sur Mix Dry/Wet parallèle** — Ratio RMS Mix 50% (latence 128 smp) = 1.0000, PDC = 128 smp

Verdict moteur : **TOUS LES TESTS SONT PASSÉS**

- [OK] **VST3 pluginval niveau 7** � Validation r�ussie
