#pragma once

#include "../engine/Ampli7Engine.h"
#include <array>

namespace rla {

struct AmpModelUiMeta {
    int id; // 1..8
    const char* name;
    const char* subtitle;
    int numKnobs; // 6 or 7
    std::array<float, 7> knobXs;
    float knobY;
    float knobSize;
    std::array<const char*, 7> knobLabels;
    bool hasVu;
    float vuLeftPct;
    float vuBottomPct;
    std::array<const char*, 3> stockFxNames;
    std::array<PedalType, 3> stockFxTypes;
};

inline const std::array<AmpModelUiMeta, 8>& getAmpCatalog() {
    static const std::array<AmpModelUiMeta, 8> kAmps {{
        { 1, "Brit Plexi 700", "Rock Classique Britannique", 6,
          {25.8f, 33.4f, 41.0f, 48.6f, 56.2f, 63.8f, 0.f}, 75.0f, 5.4f,
          {"GAIN","BASS","MIDDLE","TREBLE","PRESENCE","MASTER",""}, true, 77.6f, 52.5f,
          {"OVERDRIVE","COMP","DELAY"}, {PedalType::Overdrive, PedalType::Compressor, PedalType::Delay} },

        { 2, "Citrus Rocker 70", "Rock Lourd & Mediums Epais", 6,
          {29.5f, 37.5f, 45.5f, 53.5f, 61.5f, 69.5f, 0.f}, 73.5f, 5.7f,
          {"GAIN","BASS","MIDDLE","TREBLE","PRESENCE","MASTER",""}, true, 82.0f, 51.5f,
          {"WAH-WAH","CRUNCH","REVERB"}, {PedalType::Wah, PedalType::Overdrive, PedalType::Reverb} },

        { 3, "Ampeg SVT-7 Pro", "Basse Massive a Lampes", 6,
          {25.0f, 32.4f, 39.8f, 47.3f, 54.8f, 62.4f, 0.f}, 76.0f, 4.8f,
          {"GAIN","BASS","MIDDLE","TREBLE","PRESENCE","MASTER",""}, false, 0.f, 0.f,
          {"GATE","COMP","EQ 6-BAND"}, {PedalType::NoiseGate, PedalType::Compressor, PedalType::GraphicEQ6} },

        { 4, "Recto Twin 77", "High-Gain Moderne & Solo", 6,
          {31.2f, 39.1f, 47.0f, 54.9f, 62.8f, 70.7f, 0.f}, 75.0f, 5.0f,
          {"GAIN","BASS","MIDDLE","TREBLE","PRESENCE","MASTER",""}, false, 0.f, 0.f,
          {"OVERDRIVE","DISTO","DELAY"}, {PedalType::Overdrive, PedalType::Distortion, PedalType::Delay} },

        { 5, "Tweed Deluxe 59", "Pop, Blues & Clean Chaud", 6,
          {24.9f, 32.7f, 40.5f, 48.3f, 56.1f, 63.9f, 0.f}, 75.2f, 5.2f,
          {"GAIN","BASS","MIDDLE","TREBLE","PRESENCE","MASTER",""}, false, 0.f, 0.f,
          {"OVERDRIVE","COMP","REVERB"}, {PedalType::Overdrive, PedalType::Compressor, PedalType::Reverb} },

        { 6, "AC Chime 30", "Pop Britannique Cristalline", 7,
          {25.4f, 33.3f, 41.2f, 49.1f, 57.0f, 64.9f, 72.8f}, 74.8f, 5.0f,
          {"TOP BOOST","BASS","TREBLE","CUT","REVERB","TREMOLO","MASTER"}, false, 0.f, 0.f,
          {"TREMOLO","CRUNCH","REVERB"}, {PedalType::Tremolo, PedalType::Overdrive, PedalType::Reverb} },

        { 7, "SLO Crusher 100", "Solo Chantant & Sustain", 7,
          {26.1f, 33.9f, 41.7f, 49.5f, 57.3f, 65.1f, 72.9f}, 74.5f, 5.0f,
          {"GAIN","BASS","MIDDLE","TREBLE","PRESENCE","DEPTH","MASTER"}, false, 0.f, 0.f,
          {"OVERDRIVE","DISTO","DELAY"}, {PedalType::Overdrive, PedalType::Distortion, PedalType::Delay} },

        { 8, "Rebel 5150", "Saturation Moderne Ultra-Precise", 7,
          {28.0f, 35.8f, 43.6f, 51.4f, 59.2f, 67.0f, 74.8f}, 75.0f, 5.0f,
          {"GAIN","BASS","MIDDLE","TREBLE","RESONANCE","PRESENCE","MASTER"}, false, 0.f, 0.f,
          {"GATE","DISTO","DELAY"}, {PedalType::NoiseGate, PedalType::Distortion, PedalType::Delay} }
    }};
    return kAmps;
}

struct PedalUiMeta {
    int id; // 0..28
    int page; // 0..2
    const char* name;
    const char* category;
    const char* knobSprite; // "pknob_cream_png", etc.
    int numParams; // 0..6
    std::array<const char*, 6> paramLabels;
};

inline const std::array<PedalUiMeta, 29>& getPedalCatalog() {
    static const std::array<PedalUiMeta, 29> kPedals {{
        { 0, 2, "+ SELECT PEDAL", "Vide", "rack_knob_png", 0, {"","","","","",""} },
        { 1, 0, "Overdrive",  "Saturations", "pknob_cream_png",   3, {"DRIVE","TONE","LEVEL","","",""} },
        { 2, 0, "Distortion", "Saturations", "pknob_orange_png",  3, {"DISTO","TONE","LEVEL","","",""} },
        { 3, 0, "Fuzz",       "Saturations", "pknob_silver_png",  3, {"FUZZ","BIAS","VOLUME","","",""} },
        { 4, 0, "Wah",        "Filtre",      "pknob_black_png",   3, {"SWEEP","RES","SENS","","",""} },
        { 5, 0, "Metal",      "Saturations", "pknob_black_png",   5, {"GAIN","LOW","MID","HIGH","LEVEL",""} },
        { 6, 0, "Flanger",    "Modulation",  "pknob_silver_png",  4, {"MANUAL","DEPTH","RATE","RES","",""} },
        { 7, 0, "Tremolo",    "Modulation",  "pknob_cream_png",   3, {"RATE","DEPTH","WAVE","","",""} },
        { 8, 0, "Panner",     "Modulation",  "pknob_copper_png",  3, {"RATE","DEPTH","WIDTH","","",""} },
        { 9, 0, "Phaser",     "Modulation",  "pknob_black_png",   3, {"SPEED","DEPTH","FB","","",""} },
        {10, 0, "Octaver",    "Pitch",       "pknob_silver_png",  3, {"SUB 1","SUB 2","DIRECT","","",""} },
        {11, 1, "Whammy",     "Pitch",       "pknob_pointer_png", 3, {"PEDAL","SHIFT","MIX","","",""} },
        {12, 1, "Chorus",     "Modulation",  "pknob_silver_png",  4, {"RATE","DEPTH","MIX","TONE","",""} },
        {13, 1, "Doubler",    "Modulation",  "pknob_black_png",   3, {"DETUNE","DELAY","WIDTH","","",""} },
        {14, 1, "Pitch",      "Pitch",       "pknob_orange_png",  3, {"SEMI","FINE","MIX","","",""} },
        {15, 1, "Bass Pitch", "Pitch",       "pknob_silver_png",  3, {"LOW OCT","FIFTH","DIRECT","","",""} },
        {16, 1, "Delay",      "Delay",       "pknob_silver_png",  4, {"TIME","FB","MIX","HI-CUT","",""} },
        {17, 1, "Lady",       "Delay",       "pknob_copper_png",  4, {"TIME","FLUTTER","REPEAT","MIX","",""} },
        {18, 1, "Reverb",     "Reverb",      "rack_knob_png",     4, {"DECAY","PRE-DLY","DAMP","MIX","",""} },
        {19, 1, "Spring",     "Reverb",      "pknob_cream_png",   3, {"DWELL","TONE","MIX","","",""} },
        {20, 1, "Plate",      "Reverb",      "pknob_silver_png",  3, {"DECAY","BRIGHT","MIX","","",""} },
        {21, 2, "Compressor", "Dynamique",   "pknob_silver_png",  3, {"SUSTAIN","ATTACK","LEVEL","","",""} },
        {22, 2, "Axxpress",   "Dynamique",   "rack_knob_png",     3, {"THRESH","RATIO","SUSTAIN","","",""} },
        {23, 2, "Enhancer",   "Harmoniques", "pknob_copper_png",  3, {"DRIVE","PRESENCE","WARMTH","","",""} },
        {24, 2, "Harmonizer", "Harmoniques", "pknob_silver_png",  3, {"INTERVAL","SCALE","MIX","","",""} },
        {25, 2, "Gate",       "Dynamique",   "pknob_pointer_png", 3, {"THRESH","DECAY","HOLD","","",""} },
        {26, 2, "Gate Comp",  "Dynamique",   "pknob_orange_png",  3, {"COMP","GATE","OUT","","",""} },
        {27, 2, "Tone",       "EQ",          "pknob_copper_png",  3, {"TILT","CONTOUR","OUTPUT","","",""} },
        {28, 2, "EQ 6-Band",  "EQ",          "pknob_black_png",   6, {"100Hz","400Hz","800Hz","1.6k","3.2k","6.4k"} }
    }};
    return kPedals;
}

} // namespace rla
