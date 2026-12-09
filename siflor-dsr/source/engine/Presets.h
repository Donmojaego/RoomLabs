#pragma once
// SIFLOR DSR — presets d'usine (catégorie, nom, seuil dB, plage dB, focus Hz, mode 0 Split / 1 Wide / 2 Spectral)
namespace sf
{
struct Preset { const char* cat; const char* name; float thr, range, focus; int mode; };
inline constexpr Preset kPresets[] = {
    { "Départ",  "Martin-pêcheur (défaut)", -30.f,  8.f, 6500.f, 0 },
    { "Départ",  "Touche légère",           -26.f,  4.f, 6500.f, 0 },
    { "Départ",  "Spectral transparent",    -32.f,  7.f, 7000.f, 2 },
    { "Voix",    "Voix masculine",          -30.f,  8.f, 5200.f, 0 },
    { "Voix",    "Voix féminine",           -30.f,  8.f, 7500.f, 0 },
    { "Voix",    "Voix enfant",             -28.f,  7.f, 8500.f, 2 },
    { "Voix",    "Voix grave douce",        -34.f,  6.f, 4500.f, 2 },
    { "Rap",     "Rap agressif",            -34.f, 12.f, 6800.f, 0 },
    { "Rap",     "Rap mélodique",           -30.f,  9.f, 7200.f, 2 },
    { "Rap",     "Ad-libs",                 -28.f, 10.f, 6500.f, 1 },
    { "Chant",   "Chant pop brillant",      -32.f,  8.f, 8000.f, 2 },
    { "Chant",   "Chant R&B",               -30.f,  7.f, 7000.f, 2 },
    { "Chant",   "Chœurs",                  -34.f, 10.f, 7000.f, 1 },
    { "Chant",   "Afro / Kompa",            -30.f,  8.f, 6200.f, 0 },
    { "Parlé",   "Podcast",                 -32.f,  8.f, 5800.f, 1 },
    { "Parlé",   "Voix off",                -30.f,  6.f, 6000.f, 2 },
    { "Parlé",   "Diction rapide",          -28.f, 10.f, 6500.f, 0 },
    { "Fort",    "Sifflantes très dures",   -38.f, 16.f, 6800.f, 0 },
    { "Fort",    "Micro brillant",          -36.f, 12.f, 9000.f, 2 },
    { "Fort",    "Cymbales / hi-hats",      -32.f, 10.f, 10000.f, 2 },
};
inline constexpr int kNumPresets = (int) (sizeof (kPresets) / sizeof (kPresets[0]));
} // namespace sf
