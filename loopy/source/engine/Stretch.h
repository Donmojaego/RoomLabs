#pragma once
// =============================================================================
// LOOPY — calage d'une boucle sur le tempo et la tonalité (hors fil audio).
// WSOLA (recouvrement-addition avec recherche de similarité) pour la durée, puis rééchantillonnage
// (interpolation d'Hermite) pour la hauteur et la fréquence d'échantillonnage.
// La boucle est lue de façon circulaire : le résultat reboucle sans couture.
// =============================================================================
#include <vector>

namespace loopy
{
struct Audio { std::vector<float> l, r; int size() const { return (int) l.size(); } };

// src : boucle d'origine (srcRate), srcBars mesures à srcBpm.
// Résultat : exactement srcBars mesures à hostBpm, transposé de `semis` demi-tons, à outRate.
Audio stretchLoop (const Audio& src, double srcRate, double srcBpm, int srcBars, double hostBpm, double semis, double outRate);

int loopLengthSamples (int bars, double bpm, double rate);
} // namespace loopy
