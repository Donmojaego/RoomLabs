#include "A2MDSP.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace rl::a2m
{
void Engine::prepare (double s)
{
    sr = s; dec = sr > 64000 ? 4 : 2;
    ring.assign (W, 0.f); frame.assign (W, 0.f); diff.assign (W / 2, 0.f);
    chordRing.resize (fftSize); window.resize (fftSize); spectrum.resize (fftSize);
    magnitude.resize (fftSize / 2); twiddle.resize (fftSize / 2); bitReverse.resize (fftSize);
    for (int i = 0; i < fftSize; ++i)
    {
        window[i] = .5f - .5f * std::cos (2.f * std::numbers::pi_v<float> * i / fftSize);
        unsigned value = i, reversed = 0;
        for (int bit = 1; bit < fftSize; bit <<= 1) { reversed = (reversed << 1) | (value & 1); value >>= 1; }
        bitReverse[i] = int (reversed);
        if (i < fftSize / 2) twiddle[i] = std::polar (1.f, -2.f * std::numbers::pi_v<float> * i / fftSize);
    }
    reset();
}

void Engine::reset()
{
    std::fill (ring.begin(), ring.end(), 0.f); rpos = hopCnt = decCnt = 0; decAcc = aa1 = aa2 = 0;
    curNote = candNote = -1; candFrames = offFrames = 0; prevDb = -120;
    lpS = hpS = hpX = envL = envM = envH = slowL = slowM = slowH = 0; refractory = drumOff = pend = 0; pL = pM = pH = 0; drumNote = -1;
    meter.note.store (-1);
    meter.chord.store (-1);
    chordPosition = chordCounter = chordFill = 0; lastMode = -1;
    held = {}; present = {}; absent = {};
}

void Engine::analyseChord (int off, Event* events, int& count)
{
    double power = 0;
    for (int i = 0; i < fftSize; ++i)
    {
        const auto sample = chordRing[(chordPosition + i) % fftSize];
        power += double (sample) * sample;
        spectrum[bitReverse[i]] = sample * window[i];
    }
    const auto db = float (10 * std::log10 (power / fftSize + 1e-12));
    meter.levelDb.store (db);
    std::array<float,128> candidates{};
    if (db > prm.threshDb)
    {
        for (int size = 2; size <= fftSize; size *= 2)
            for (int start = 0; start < fftSize; start += size)
                for (int j = 0; j < size / 2; ++j)
                {
                    const auto odd = spectrum[start + j + size / 2] * twiddle[j * fftSize / size];
                    const auto even = spectrum[start + j];
                    spectrum[start + j] = even + odd;
                    spectrum[start + j + size / 2] = even - odd;
                }
        const double binHz = sr / (dec * fftSize);
        const int end = std::min (fftSize / 2 - 2, int (5000 / binHz));
        float strongest = 0;
        for (int i = 1; i <= end + 1; ++i) strongest = std::max (strongest, magnitude[i] = std::abs (spectrum[i]));
        std::array<double,128> frequency{};
        for (int i = 2; i <= end; ++i)
        {
            const auto peak = magnitude[i];
            if (peak < strongest * .09f || peak <= magnitude[i-1] || peak <= magnitude[i+1]) continue;
            const auto a = std::log (std::max (1e-12f, magnitude[i-1]));
            const auto b = std::log (peak), c = std::log (std::max (1e-12f, magnitude[i+1]));
            const auto hz = (i + .5f * (a-c) / (a-2*b+c)) * binHz;
            const auto pitch = 69 + 12 * std::log2 (hz / 440);
            const int note = int (std::lround (pitch));
            if (note < 0 || note >= 128 || std::abs (pitch - note) > .42) continue;
            if (peak > candidates[note]) { candidates[note] = peak; frequency[note] = hz; }
        }
        // Suppress upper partials explained by a stronger lower fundamental.
        for (int note = 0; note < 128; ++note)
            for (int lower = 0; candidates[note] > 0 && lower < note; ++lower)
                if (candidates[lower] > 1.65f * candidates[note])
                {
                    const auto ratio = frequency[note] / frequency[lower];
                    if (ratio >= 1.95 && std::abs (ratio - std::round (ratio)) < .035)
                        candidates[note] = 0;
                }
        for (int voice = 0; voice < 8; ++voice)
        {
            const auto peak = std::max_element (candidates.begin(), candidates.end());
            if (*peak <= 0) break;
            const int note = int (peak - candidates.begin()) + prm.transpose;
            if (note >= std::max (0, prm.lowNote) && note <= std::min (127, prm.highNote))
                present[note] = std::max (1, present[note]), absent[note] = -1;
            *peak = 0;
        }
    }
    unsigned classes = 0;
    int lowest = -1;
    const int minFrames = std::max (1, int (std::ceil (prm.minLenMs * .001 * sr / (dec * chordHop))));
    for (int note = 0; note < 128; ++note)
    {
        if (absent[note] == -1)
        {
            absent[note] = 0;
            present[note] = std::min (100, present[note] + 1);
            if (!held[note] && present[note] > minFrames && count < kMaxEvents)
            {
                emit (events, count, off, note, int (std::clamp (100 + prm.velSens * (db + 18) * 3, 1.f, 127.f)));
                held[note] = true;
            }
        }
        else
        {
            present[note] = 0;
            if (held[note] && ++absent[note] >= 2 && count < kMaxEvents)
            {
                emit (events, count, off, note, 0);
                held[note] = false;
            }
        }
        if (held[note]) { classes |= 1u << (note % 12); if (lowest < 0) lowest = note; }
    }
    constexpr unsigned templates[]{0x091,0x089,0x049,0x111,0x491,0x891,0x489,0x085,0x0a1};
    int chord = -1;
    for (int root = 0; root < 12; ++root)
        for (int quality = 0; quality < int (std::size (templates)); ++quality)
        {
            const auto pattern = templates[quality] << root;
            if (((pattern | (pattern >> 12)) & 4095u) == classes) chord = root * 16 + quality;
        }
    meter.note.store (lowest);
    meter.chord.store (chord);
}

void Engine::analyseFrame (int off, Event* ev, int& ne)
{
    for (int i = 0; i < W; ++i) frame[(size_t) i] = ring[(size_t) ((rpos + i) % W)];
    double e = 0; for (float v : frame) e += (double) v * v;
    const float db = (float) (10 * std::log10 (e / W + 1e-12));
    meter.levelDb.store (db);
    // YIN : différence cumulée normalisée
    const int maxT = W / 2;
    const double dsr = sr / dec;
    const int minT = std::max (2, (int) (dsr / 1500.0));
    diff[0] = 1;
    double run = 0; int best = -1;
    for (int t = 1; t < maxT; ++t)
    {
        double d = 0;
        for (int i = 0; i < maxT; ++i) { const double x = frame[(size_t) i] - frame[(size_t) (i + t)]; d += x * x; }
        run += d; diff[(size_t) t] = (float) (run > 0 ? d * t / run : 1);
    }
    for (int t = minT; t < maxT - 1; ++t)
        if (diff[(size_t) t] < 0.15f) { while (t + 1 < maxT - 1 && diff[(size_t) (t + 1)] < diff[(size_t) t]) ++t; best = t; break; }
    float hz = 0, conf = 0;
    if (best > 0)
    {
        const float a = diff[(size_t) (best - 1)], b = diff[(size_t) best], c = diff[(size_t) (best + 1)];
        const float den = a - 2 * b + c, sh = std::abs (den) > 1e-9f ? 0.5f * (a - c) / den : 0.f;
        hz = (float) (dsr / (best + std::clamp (sh, -1.f, 1.f))); conf = 1 - b;
    }
    meter.hz.store (hz); meter.conf.store (conf);
    const int minFrames = std::max (1, (int) std::lround (prm.minLenMs * 0.001 * dsr / Hop));
    const bool voiced = db > prm.threshDb && hz > 0;
    int note = -1;
    if (voiced) { note = (int) std::lround (69 + 12 * std::log2 (hz / 440.0)) + prm.transpose; if (note < prm.lowNote || note > prm.highNote) note = -1; }
    const bool attack = db > prevDb + 9 && db > prm.threshDb;
    prevDb = db;
    const int vel = (int) std::clamp (100 + prm.velSens * (db + 18) * 3.f, 1.f, 127.f);
    if (note >= 0 && (note != curNote || attack))
    {
        if (note == candNote) ++candFrames; else { candNote = note; candFrames = 1; }
        if (candFrames >= minFrames || (attack && candFrames >= 1 && curNote == note))
        {
            if (curNote >= 0) emit (ev, ne, off, curNote, 0);
            curNote = note; emit (ev, ne, off, note, vel); candFrames = 0; candNote = -1;
        }
        offFrames = 0;
    }
    else if (note < 0)
    {
        candNote = -1; candFrames = 0;
        if (curNote >= 0 && ++offFrames >= 2) { emit (ev, ne, off, curNote, 0); curNote = -1; offFrames = 0; }
    }
    else offFrames = 0;
    meter.note.store (curNote);
}

int Engine::process (const float* const* in, int numCh, int n, Event* ev)
{
    int ne = 0;
    if (lastMode != prm.mode)
    {
        for (int note = 0; note < 128; ++note) if (held[note]) emit (ev, ne, 0, note, 0);
        held = {}; present = {}; absent = {};
        if (curNote >= 0) emit (ev, ne, 0, curNote, 0);
        if (drumNote >= 0) emit (ev, ne, 0, drumNote, 0);
        curNote = drumNote = candNote = -1; candFrames = offFrames = 0;
        chordFill = chordPosition = chordCounter = decCnt = hopCnt = pend = 0;
        aa1 = aa2 = 0; std::fill (ring.begin(), ring.end(), 0.f);
        meter.chord.store (-1); meter.note.store (-1); meter.hz.store (0); meter.conf.store (0);
        lastMode = prm.mode;
    }
    if (prm.mode == 2)
    {
        for (int i = 0; i < n; ++i)
        {
            float x = numCh > 1 ? .5f * (in[0][i] + in[1][i]) : in[0][i];
            if (!std::isfinite (x)) x = 0;
            aa1 += .42f * (std::clamp (x, -32.f, 32.f) - aa1);
            aa2 += .42f * (aa1 - aa2);
            if (++decCnt < dec) continue;
            decCnt = 0; chordRing[chordPosition] = aa2; chordPosition = (chordPosition + 1) % fftSize;
            chordFill = std::min (fftSize, chordFill + 1);
            if (++chordCounter >= chordHop)
            {
                chordCounter = 0;
                if (chordFill == fftSize) analyseChord (i, ev, ne);
            }
        }
        return ne;
    }
    if (prm.mode == 0)
    {
        if (drumNote >= 0) { emit (ev, ne, 0, drumNote, 0); drumNote = -1; }
        const float aa = 0.42f;   // passe-bas 2 pôles simple avant décimation
        for (int i = 0; i < n; ++i)
        {
            float x = in[0][i]; if (numCh > 1) x = 0.5f * (x + in[1][i]);
            if (! std::isfinite (x)) x = 0;
            aa1 += aa * (x - aa1); aa2 += aa * (aa1 - aa2);
            if (++decCnt >= dec)
            {
                decCnt = 0; ring[(size_t) rpos] = aa2; rpos = (rpos + 1) % W;
                if (++hopCnt >= Hop) { hopCnt = 0; analyseFrame (i, ev, ne); }
            }
        }
    }
    else
    {
        if (curNote >= 0) { emit (ev, ne, 0, curNote, 0); curNote = -1; }
        const float aL = (float) (1 - std::exp (-2 * 3.14159265 * 150 / sr)), aH = (float) std::exp (-2 * 3.14159265 * 5000 / sr);
        const float fast = (float) (1 - std::exp (-1.0 / (0.002 * sr))), slow = (float) (1 - std::exp (-1.0 / (0.15 * sr))), rel = (float) (1 - std::exp (-1.0 / (0.03 * sr)));
        const float ratio = std::pow (10.f, (std::clamp (-prm.threshDb, 10.f, 70.f) / 10.f) * 0.1f + 0.25f);   // sensibilité
        const float floorA = std::pow (10.f, prm.threshDb / 20.f);
        for (int i = 0; i < n; ++i)
        {
            float x = in[0][i]; if (numCh > 1) x = 0.5f * (x + in[1][i]);
            if (! std::isfinite (x)) x = 0;
            lpS += aL * (x - lpS); const float h = aH * (hpS + x - hpX); hpX = x; hpS = h; const float m = x - lpS - h;
            auto env = [&] (float& e, float v) { const float a = std::abs (v); e += (a > e ? fast : rel) * (a - e); };
            env (envL, lpS); env (envM, m); env (envH, h);
            slowL += slow * (envL - slowL); slowM += slow * (envM - slowM); slowH += slow * (envH - slowH);
            if (drumNote >= 0 && --drumOff <= 0) { emit (ev, ne, i, drumNote, 0); drumNote = -1; }
            if (pend > 0)
            {   // fenêtre de classement de 6 ms après l'attaque
                pL = std::max (pL, envL); pM = std::max (pM, envM); pH = std::max (pH, envH);
                if (--pend == 0)
                {
                    const int note = (pL * 1.3f >= pM && pL * 1.3f >= pH) ? 36 : (pH > pM ? 42 : 38);
                    if (drumNote >= 0) emit (ev, ne, i, drumNote, 0);
                    const float pk = 20 * std::log10 (pL + pM + pH + 1e-9f);
                    const int vel = (int) std::clamp (100 + prm.velSens * (pk + 12) * 3.f, 1.f, 127.f);
                    drumNote = std::clamp (note + prm.transpose, 0, 127); emit (ev, ne, i, drumNote, vel);
                    drumOff = (int) (0.06 * sr); meter.note.store (drumNote);
                }
                continue;
            }
            if (refractory > 0) { --refractory; continue; }
            const float rL = envL / (slowL + 1e-5f), rM = envM / (slowM + 1e-5f), rH = envH / (slowH + 1e-5f);
            const float tot = envL + envM + envH;
            if (tot > floorA && std::max ({ rL, rM, rH }) > ratio)
            {
                pend = std::max (1, (int) (0.006 * sr)); pL = pM = pH = 0;
                refractory = (int) (std::max (30.f, prm.minLenMs) * 0.001 * sr);
            }
        }
        meter.levelDb.store (20 * std::log10 (envL + envM + envH + 1e-9f));
    }
    return ne;
}
} // namespace rl::a2m
