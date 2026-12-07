#pragma once
// Shake It — effets « Avancé » (07/12/2026) : STRING, TANGA, SHORTY.
//  STRING : destructeur rythmique — répétitions au 1/16 calées sur le tempo + réduction de résolution.
//  TANGA  : spatialise la basse — élargissement stéréo au-dessus de ~150 Hz (effet Haas), puis doubleur modulé.
//  SHORTY : beaucoup plus de grave (plateau +12 dB vers 90 Hz) prolongé, avec respiration façon sidechain à la noire.
// Tout est contourné à 0 % ; aucune allocation dans le traitement (tampons préparés dans prepare()).
#include <cmath>
#include <vector>
#include <algorithm>

namespace shk {
class BootyFx
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate > 1000 ? sampleRate : 48000;
        slice.assign ((size_t) (sr * 1.0) + 8, 0.f);                // une double-croche jusqu'à 15 BPM
        dl.assign ((size_t) (sr * 0.06) + 8, 0.f); dr.assign (dl.size(), 0.f);
        reset();
    }
    void reset() { std::fill (slice.begin(), slice.end(), 0.f); std::fill (dl.begin(), dl.end(), 0.f); std::fill (dr.begin(), dr.end(), 0.f);
                   w = 0; hp1 = hp2 = 0; ls1 = ls2 = 0; lsy1 = lsy2 = 0; crushHold = 0; crushCnt = 0; env = 0; phLfo = 0; sliceIdx = -1; }

    // ppq : position en noires au début du bloc (ou -1 si l'hôte ne joue pas) ; bpm > 0
    void process (float* l, float* r, int n, float aString, float aTanga, float aShorty, double bpm, double ppq)
    {
        if (aString < 0.005f && aTanga < 0.005f && aShorty < 0.005f) { sliceIdx = -1; return; }
        if (bpm <= 0) bpm = 120;
        const double spb = 60.0 / bpm * sr;                 // échantillons par noire
        const int sixteenth = std::max (16, std::min ((int) slice.size() - 1, (int) (spb / 4)));
        const double beat0 = ppq >= 0 ? ppq : internalBeat;
        // filtres : passe-haut 150 Hz (Tanga), plateau grave 90 Hz (Shorty)
        const float hpA = (float) std::exp (-2.0 * 3.14159265 * 150.0 / sr);
        designShelf (90.0, 12.0 * aShorty);
        for (int i = 0; i < n; ++i)
        {
            const double beat = beat0 + i / spb;
            float x = 0.5f * (l[i] + (r ? r[i] : l[i]));
            float L = r ? l[i] : x, R = r ? r[i] : x;

            // ---- SHORTY : grave + prolongation + respiration
            if (aShorty > 0.005f)
            {
                const float y = b0 * x + b1 * ls1 + b2 * ls2 - a1 * lsy1 - a2 * lsy2; ls2 = ls1; ls1 = x; lsy2 = lsy1; lsy1 = y;
                const float boost = y - x;                          // la part de grave ajoutée
                const float ax = std::abs (boost);
                env = ax > env ? ax : env * (float) std::exp (-1.0 / (sr * (0.08 + 0.5 * aShorty)));   // prolonge la fin
                const float tail = std::copysign (std::min (ax, env), boost) * 0.5f * aShorty + boost;
                const double fr = beat - std::floor (beat);
                const float duck = 1.f - 0.55f * aShorty * (float) std::pow (1.0 - fr, 3.0);           // pompe à la noire
                L = (L + tail) * duck; R = (R + tail) * duck; x = 0.5f * (L + R);
            }
            // ---- TANGA : stéréo + doubleur sur le haut de la basse
            if (aTanga > 0.005f)
            {
                const float hp = x - (hp1 = hp1 * hpA + x * (1 - hpA));
                dl[(size_t) w] = hp; dr[(size_t) w] = hp;
                const double haas = (0.004 + 0.018 * aTanga) * sr;
                phLfo += 0.6 / sr; if (phLfo > 1) phLfo -= 1;
                const double mod = (0.012 + 0.003 * std::sin (6.2831853 * phLfo)) * sr;
                const float dR = tap (dr, haas), dbl = aTanga > 0.5f ? tap (dl, mod) * (aTanga - 0.5f) * 1.4f : 0.f;
                const float side = aTanga * (dR - hp) * 0.9f;
                L += -side + dbl; R += side - dbl;
                w = (w + 1) % (int) dl.size();
            }
            // ---- STRING : répétitions au 1/16 + destruction
            if (aString > 0.005f)
            {
                const long idx = (long) std::floor (beat * 4.0);    // numéro de double-croche
                const int inSlice = (int) ((beat * 4.0 - (double) idx) * sixteenth);
                if (idx != sliceIdx) { sliceIdx = idx; repeat = ((idx & 1) == 1) && (hash (idx) < aString); }
                const int k = std::clamp (inSlice, 0, sixteenth - 1);
                float m = 0.5f * (L + R);
                if (! repeat) slice[(size_t) k] = m; else m = slice[(size_t) k];
                const float fade = std::min (1.f, std::min (k, sixteenth - k) / 64.f);
                // destruction : résolution et fréquence réduites
                const int hold = 1 + (int) (aString * 10);
                if (crushCnt++ % hold == 0) { const float q = std::pow (2.f, 15.f - 11.f * aString); crushHold = std::round (m * q) / q; }
                const float wet = repeat ? m * fade : crushHold;
                const float mixA = 0.35f + 0.6f * aString;
                L = L * (1 - mixA) + wet * mixA; R = R * (1 - mixA) + wet * mixA;
            }
            auto safe = [] (float o) { const float a = std::abs (o); if (a > 0.9f) o = std::copysign (0.9f + 0.1f * std::tanh ((a - 0.9f) / 0.1f), o); return std::isfinite (o) ? o : 0.f; };
            l[i] = safe (L); if (r) r[i] = safe (R);
        }
        if (ppq < 0) internalBeat += n / spb;
    }

private:
    static float hash (long i) { unsigned x = (unsigned) (i * 2654435761u); x ^= x >> 13; x *= 0x5bd1e995u; x ^= x >> 15; return (x & 0xffff) / 65535.f; }
    float tap (const std::vector<float>& b, double d) const
    {
        double p = w - d; while (p < 0) p += (double) b.size();
        const int i0 = (int) p; const float f = (float) (p - i0); const int i1 = (i0 + 1) % (int) b.size();
        return b[(size_t) i0] * (1 - f) + b[(size_t) i1] * f;
    }
    void designShelf (double f, double gainDb)       // plateau grave (RBJ)
    {
        const double A = std::pow (10.0, gainDb / 40.0), w0 = 2 * 3.14159265 * f / sr, cs = std::cos (w0), sn = std::sin (w0), al = sn / 2 * std::sqrt (2.0);
        const double a0 = (A + 1) + (A - 1) * cs + 2 * std::sqrt (A) * al;
        b0 = (float) (A * ((A + 1) - (A - 1) * cs + 2 * std::sqrt (A) * al) / a0); b1 = (float) (2 * A * ((A - 1) - (A + 1) * cs) / a0);
        b2 = (float) (A * ((A + 1) - (A - 1) * cs - 2 * std::sqrt (A) * al) / a0);
        a1 = (float) (-2 * ((A - 1) + (A + 1) * cs) / a0); a2 = (float) (((A + 1) + (A - 1) * cs - 2 * std::sqrt (A) * al) / a0);
    }
    double sr = 48000, internalBeat = 0, phLfo = 0;
    std::vector<float> slice, dl, dr; int w = 0;
    float hp1 = 0, hp2 = 0, ls1 = 0, ls2 = 0, lsy1 = 0, lsy2 = 0, b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    float crushHold = 0, env = 0; unsigned crushCnt = 0; long sliceIdx = -1; bool repeat = false;
};
} // namespace shk
