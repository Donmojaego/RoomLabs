#pragma once
// Bruce Lay — presets d'usine (source unique : le plugin et les tests anti-clipping lisent cette liste).
// INPUT / OUTPUT ne sont jamais modifiés par un preset.
#include "BruceEngine.h"

namespace bl
{
struct Preset
{
    const char* cat; const char* name;
    bool sync; int div; float timeMs; float fb; float pre; float mix; int mode; int taps;
    float lv[kTaps];
    bool eq; float lo, hi; bool pitch; float semi; bool verb; float vamt; bool stut; int sdiv;
};
// div : 4 = 1/16, 5 = 1/16D, 6 = 1/8T, 7 = 1/8, 8 = 1/8D, 9 = 1/4T, 10 = 1/4, 11 = 1/4D, 13 = 1/2
// mode : 0 STEREO, 1 PING-PONG, 2 MONO, 3 MONO → STEREO
inline const Preset kPresets[] = {
    { "Clean", "Bruce Classic",      true, 7, 375, .45f, 0, .30f, 0, 5, { 1, 1, 1, 1, 1, 1, 1, 1 }, false, 120, 9000, false, 0, false, 0, false, 4 },
    { "Clean", "Quarter Clean",      true, 10, 500, .40f, 0, .28f, 0, 4, { 1, 1, 1, 1, 1, 1, 1, 1 }, false, 100, 12000, false, 0, false, 0, false, 4 },
    { "Clean", "Dotted Eighth",      true, 8, 560, .50f, 0, .30f, 0, 6, { 1, .9f, .9f, .8f, .8f, .7f, 1, 1 }, true, 150, 8000, false, 0, false, 0, false, 4 },
    { "Clean", "Triplet Steps",      true, 6, 250, .42f, 0, .26f, 0, 6, { 1, .8f, 1, .8f, 1, .8f, 1, 1 }, false, 120, 10000, false, 0, false, 0, false, 4 },
    { "Slapback", "Rockabilly Slap", false, 7, 95, .10f, 0, .30f, 2, 1, { 1, 0, 0, 0, 0, 0, 0, 0 }, true, 200, 5500, false, 0, false, 0, false, 4 },
    { "Slapback", "Double Slap",     false, 7, 120, .25f, 0, .28f, 0, 2, { 1, .7f, 0, 0, 0, 0, 0, 0 }, true, 180, 6000, false, 0, false, 0, false, 4 },
    { "Slapback", "Tight Doubler",   false, 7, 28, .0f, 0, .35f, 3, 2, { 1, .8f, 0, 0, 0, 0, 0, 0 }, false, 120, 12000, false, 0, false, 0, false, 4 },
    { "Vocal", "Vocal Throw",        true, 10, 500, .38f, 20, .22f, 0, 4, { 1, .9f, .8f, .7f, 1, 1, 1, 1 }, true, 300, 6500, false, 0, true, .25f, false, 4 },
    { "Vocal", "Vocal Eighth",       true, 7, 250, .35f, 0, .20f, 0, 4, { 1, 1, 1, 1, 1, 1, 1, 1 }, true, 250, 7000, false, 0, false, 0, false, 4 },
    { "Vocal", "Rap Ad-lib",         true, 8, 375, .30f, 0, .24f, 1, 3, { 1, .9f, .8f, 1, 1, 1, 1, 1 }, true, 400, 5000, false, 0, false, 0, false, 4 },
    { "Vocal", "Ballad Space",       true, 11, 750, .45f, 30, .22f, 0, 5, { 1, .9f, .9f, .8f, .8f, 1, 1, 1 }, true, 200, 6000, false, 0, true, .4f, false, 4 },
    { "Dub", "Dub Siren",            true, 8, 560, .78f, 0, .38f, 0, 8, { 1, 1, 1, 1, 1, 1, 1, 1 }, true, 300, 2500, false, 0, true, .3f, false, 4 },
    { "Dub", "King Tubby Steps",     true, 10, 500, .70f, 0, .35f, 1, 8, { 1, .9f, 1, .9f, 1, .9f, 1, .9f }, true, 250, 3000, false, 0, true, .2f, false, 4 },
    { "Dub", "Dark Tape",            true, 11, 750, .65f, 0, .32f, 2, 8, { 1, 1, 1, 1, 1, 1, 1, 1 }, true, 180, 2000, false, 0, false, 0, false, 4 },
    { "Ping-Pong", "Ping-Pong Kick", true, 7, 250, .48f, 0, .30f, 1, 6, { 1, 1, 1, 1, 1, 1, 1, 1 }, false, 120, 10000, false, 0, false, 0, false, 4 },
    { "Ping-Pong", "Wide Ping",      true, 8, 375, .55f, 0, .30f, 1, 8, { 1, 1, .9f, .9f, .8f, .8f, .7f, .7f }, true, 150, 9000, false, 0, false, 0, false, 4 },
    { "Ping-Pong", "Sixteenth Ping", true, 4, 125, .45f, 0, .25f, 1, 8, { 1, 1, 1, 1, 1, 1, 1, 1 }, true, 200, 8000, false, 0, false, 0, false, 4 },
    { "Pitch", "Octave Up Echo",     true, 10, 500, .40f, 0, .26f, 0, 4, { 1, 1, 1, 1, 1, 1, 1, 1 }, false, 120, 12000, true, 12, false, 0, false, 4 },
    { "Pitch", "Octave Down Dub",    true, 8, 560, .45f, 0, .28f, 0, 5, { 1, 1, 1, 1, 1, 1, 1, 1 }, true, 80, 5000, true, -12, false, 0, false, 4 },
    { "Pitch", "Fifth Shimmer",      true, 10, 500, .50f, 20, .26f, 3, 6, { 1, 1, 1, 1, 1, 1, 1, 1 }, false, 200, 14000, true, 7, true, .5f, false, 4 },
    { "Stutter", "Dragon Stutter",   true, 7, 250, .40f, 0, .30f, 0, 6, { 1, 1, 1, 1, 1, 1, 1, 1 }, false, 120, 10000, false, 0, false, 0, true, 4 },
    { "Stutter", "Glitch Kick",      true, 4, 125, .50f, 0, .30f, 1, 8, { 1, .8f, 1, .8f, 1, .8f, 1, .8f }, true, 300, 9000, false, 0, false, 0, true, 2 },
    { "Stutter", "Triplet Chop",     true, 6, 250, .45f, 0, .28f, 0, 6, { 1, 1, 1, 1, 1, 1, 1, 1 }, false, 150, 10000, false, 0, false, 0, true, 3 },
    { "Ambient", "Enter the Void",   true, 13, 1000, .75f, 40, .35f, 3, 8, { 1, 1, 1, 1, 1, 1, 1, 1 }, true, 200, 7000, false, 0, true, .7f, false, 4 },
    { "Ambient", "Water Flow",       true, 11, 750, .60f, 0, .32f, 1, 8, { .8f, 1, .8f, 1, .8f, 1, .8f, 1 }, true, 250, 6000, true, 12, true, .6f, false, 4 },
    { "Ambient", "Mountain Echoes",  true, 13, 1000, .55f, 60, .30f, 0, 8, { 1, .9f, .8f, .7f, .6f, .5f, .4f, .3f }, true, 150, 5000, false, 0, true, .45f, false, 4 },
    { "Creative", "Shaolin Bells",   true, 6, 333, .50f, 0, .28f, 1, 8, { 1, .6f, 1, .6f, 1, .6f, 1, .6f }, false, 400, 16000, true, 7, true, .3f, false, 4 },
    { "Creative", "Lo-Fi Kung Fu",   true, 8, 375, .55f, 0, .32f, 2, 6, { 1, 1, 1, 1, 1, 1, 1, 1 }, true, 500, 2200, false, 0, false, 0, true, 4 },
};
inline constexpr int kNumPresets = (int) (sizeof (kPresets) / sizeof (kPresets[0]));

inline Params presetParams (const Preset& p, double bpm)
{
    Params q; q.sync = p.sync; q.div = q.divR = p.div; q.timeMs = q.timeRMs = p.timeMs; q.bpm = bpm; q.feedback = q.feedbackR = p.fb;
    q.predelayMs = p.pre; q.mix = p.mix; q.mode = p.mode; q.link = true; q.tapsOn = p.taps;
    for (int i = 0; i < kTaps; ++i) { q.tapLevel[(size_t) i] = p.lv[i]; q.tapFx[(size_t) i] = true; }
    q.eqOn = p.eq; q.eqLowHz = p.lo; q.eqHighHz = p.hi; q.pitchOn = p.pitch; q.pitchSemi = p.semi; q.verbOn = p.verb; q.verbAmt = p.vamt; q.stutOn = p.stut; q.stutDiv = p.sdiv;
    return q;
}
} // namespace bl
