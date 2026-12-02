#include "LoopEngine.h"
#include <algorithm>
#include <cmath>

namespace loopy
{
namespace { constexpr double PI = 3.14159265358979323846; }

void Engine::prepare (double s, int maxBlock)
{
    sr = s; const size_t mb = (size_t) std::max (16, maxBlock);
    fxL.assign (mb, 0); fxR.assign (mb, 0); dryL.assign (mb, 0); dryR.assign (mb, 0);
    ringL.assign ((size_t) (sr * 4), 0); ringR.assign ((size_t) (sr * 4), 0); ringPos = 0;
    chL.assign ((size_t) (sr * 0.05), 0); chR.assign ((size_t) (sr * 0.05), 0); chPos = 0;
    for (int t = 0; t < kTracks; ++t) { gS[(size_t) t] = 0; panS[(size_t) t] = 0; }
    stuttering = false; absPos = 0; internalPpq = 0; masterS = std::pow (10.f, (prm.masterDb - 3.f) / 20.f);
}

int Engine::noteOn (int note)
{
    const int t = trackForNote (note); if (t < 0) return -1;
    if (held[(size_t) t] == 0) gBeat[(size_t) t] = 0;          // le stem repart de son début
    ++held[(size_t) t]; return t;
}
void Engine::noteOff (int note)
{
    const int t = trackForNote (note); if (t < 0) return;
    if (held[(size_t) t] > 0) --held[(size_t) t];
}

void Engine::setTransport (double b, double p, bool playing, bool pv)
{
    bpm = std::clamp (b > 0 ? b : 120.0, 30.0, 300.0); hostPlay = playing; preview = pv;
    if (playing) ppq = p; else ppq = internalPpq;
}

// position de lecture dans la boucle rendue (en échantillons), effets de lecture compris
double Engine::readPos (const Rendered& r, double beatInLoop, double loopBeats, bool fx) const
{
    const double N = r.a.size(); double b = beatInLoop;
    if (fx && ! prm.original)
    {
        if (prm.melodyOn)
        {
            // Melody Design : la boucle est découpée en croches ; certaines croches sont remplacées par une autre
            // (répétition, anticipation, reprise) selon une graine — variations rythmiques/mélodiques sans sortir de la gamme
            const double step = 0.5; const int nSteps = std::max (1, (int) std::llround (loopBeats / step));
            const int k = std::min (nSteps - 1, (int) (b / step)); const double inStep = b - k * step;
            uint32_t h = (uint32_t) k * 2654435761u ^ prm.melodySeed * 40503u; h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
            if ((h & 0xFFFF) / 65535.0 < prm.melodyAmount)
            {
                static const int moves[6] = { -1, -2, 1, -4, 2, -8 };
                int src = k + moves[(h >> 16) % 6]; src = ((src % nSteps) + nSteps) % nSteps; b = src * step + inStep;
            }
        }
        if (prm.reverseOn)
        {
            const double seg = prm.reverseMode == 0 ? loopBeats : prm.reverseMode == 1 ? 1.0 : 2.0;
            const double s0 = std::floor (b / seg) * seg; b = s0 + (seg - (b - s0)) - 1e-9;
        }
    }
    double pos = b / loopBeats * N; pos = std::fmod (pos, N); if (pos < 0) pos += N;
    return pos;
}

static inline float rd (const std::vector<float>& x, double pos)
{
    const int n = (int) x.size(); int i = (int) pos; const float f = (float) (pos - i); i %= n; const int j = (i + 1) % n;
    return x[(size_t) i] + (x[(size_t) j] - x[(size_t) i]) * f;
}

void Engine::process (float* outL, float* outR, int n)
{
    n = std::min (n, (int) fxL.size());
    bool anyGate = false; for (int t = 0; t < kTracks; ++t) anyGate |= held[(size_t) t] > 0;
    // Play de l'hôte seul = silence ; on joue si LOOPY est en lecture (écoute) ou si une note du piano roll tient un stem
    const bool running = preview || anyGate;
    const double dBeat = bpm / 60.0 / sr;
    std::fill (dryL.begin(), dryL.begin() + n, 0.f); std::fill (dryR.begin(), dryR.begin() + n, 0.f);
    std::fill (fxL.begin(), fxL.begin() + n, 0.f); std::fill (fxR.begin(), fxR.begin() + n, 0.f);
    bool anySolo = false; for (auto& t : prm.t) anySolo |= t.solo;
    const Rendered* pv = previewSlot.load();
    const float sm = (float) (1 - std::exp (-1.0 / (0.005 * sr)));
    const float smFast = (float) (1 - std::exp (-1.0 / (0.0004 * sr)));    // attaque d'une note : l'attaque du stem reste nette
    const float smRel = (float) (1 - std::exp (-1.0 / (0.0015 * sr)));     // fin de note : arrêt net, sans clic
    for (int t = 0; t < kTracks; ++t)
    {
        const Rendered* r = slot[(size_t) t].load();
        const auto& tp = prm.t[(size_t) t];
        const bool gate = held[(size_t) t] > 0;
        const bool audible = (preview || gate) && pv == nullptr && r && r->a.size() > 0 && ! tp.mute && (! anySolo || tp.solo);
        const float tgt = audible ? std::pow (10.f, tp.volDb / 20.f) : 0.f;
        float& g = gS[(size_t) t]; float& pn = panS[(size_t) t];
        if (! r || r->a.size() == 0) { g = 0; gBeat[(size_t) t] += n * dBeat; continue; }
        const bool byNote = gate || (! preview && g > 1e-5f);          // position : depuis le début de la note (fondu de fin compris)
        const double loopBeats = r->bars * 4.0;
        const bool toFx = tp.fx;
        float* L = toFx ? fxL.data() : dryL.data(); float* R = toFx ? fxR.data() : dryR.data();
        double acc = 0;
        // fondu de 2 ms aux frontières de tranche quand une lecture « sautée » est active (Melody/Reverse)
        const bool jumpy = toFx && ! prm.original && (prm.melodyOn || prm.reverseOn);
        const double sliceBeats = prm.reverseOn && prm.reverseMode == 0 ? loopBeats : prm.reverseOn && prm.reverseMode == 1 ? 1.0 : 0.5;
        const double fadeBeats = 0.002 * bpm / 60.0;
        for (int i = 0; i < n; ++i)
        {
            g += (gate && g < tgt ? smFast : byNote && ! gate ? smRel : sm) * (tgt - g); pn += sm * (tp.pan - pn);
            if (g < 1e-5f) continue;
            const double beat = byNote ? gBeat[(size_t) t] + i * dBeat : ppq + i * dBeat;
            double bl = std::fmod (beat, loopBeats); if (bl < 0) bl += loopBeats;
            const double pos = readPos (*r, bl, loopBeats, toFx);
            float l = rd (r->a.l, pos), rr = rd (r->a.r, pos);
            if (jumpy)
            {
                const double ph = std::fmod (bl, sliceBeats), toEdge = std::min (ph, sliceBeats - ph);
                if (toEdge < fadeBeats) { const float e = (float) (toEdge / fadeBeats); l *= e; rr *= e; }
            }
            const float gl = g * (pn > 0 ? 1 - pn : 1.f), gr = g * (pn < 0 ? 1 + pn : 1.f);
            L[i] += l * gl; R[i] += rr * gr; acc += (double) l * l * g * g;
        }
        gBeat[(size_t) t] += n * dBeat;
        meter.gate[(size_t) t].store (gate);
        meter.lvl[(size_t) t].store (n > 0 ? (float) std::sqrt (acc / n) : 0.f);
    }
    // ---- écoute du navigateur (sans effets)
    {
        const bool on = pv && pv->a.size() > 0;
        if (on) pvLast = pv;
        const Rendered* r = on ? pv : pvLast;
        if (r && r->a.size() > 0 && (on || pvG > 1e-5f))
        {
            const double loopBeats = r->bars * 4.0;
            for (int i = 0; i < n; ++i)
            {
                pvG += sm * ((on ? 1.f : 0.f) - pvG);
                double bl = std::fmod ((running ? ppq : 0.0) + i * dBeat, loopBeats); if (bl < 0) bl += loopBeats;
                const double pos = bl / loopBeats * r->a.size();
                dryL[(size_t) i] += rd (r->a.l, pos) * pvG; dryR[(size_t) i] += rd (r->a.r, pos) * pvG;
            }
        }
    }
    // ---- bus d'effets : Stutter puis Chorus
    const bool fxOn = ! prm.original;
    const int ringN = (int) ringL.size();
    const double divB = divBeats (prm.stutterDiv);
    const float stInc = (float) (1.0 / (0.003 * sr));
    const int chN = (int) chL.size();
    chMixS += 0.f;
    for (int i = 0; i < n; ++i)
    {
        float l = fxL[(size_t) i], r = fxR[(size_t) i];
        ringL[(size_t) ringPos] = l; ringR[(size_t) ringPos] = r;
        const double beat = ppq + i * dBeat;
        const bool want = fxOn && prm.stutterOn && running;
        if (want && ! stuttering)
        {   // départ sur la prochaine division de la grille : on garde la tranche qui commence là
            const double nextGrid = std::ceil (beat / divB - 1e-9) * divB;
            if (beat >= nextGrid - dBeat * 0.5) { stuttering = true; stAnchor = absPos; stPeriodBeats = divB; stStartBeat = beat; }
        }
        if (! want && stuttering && stG <= 0) stuttering = false;
        stG = std::clamp (stG + ((want && stuttering) ? stInc : -stInc), 0.f, 1.f);
        if (stuttering)
        {
            const int per = std::max (16, (int) std::llround (stPeriodBeats * 60.0 / bpm * sr));
            const int64_t since = absPos - stAnchor; const int inPer = (int) (since % per);
            int src = (int) ((stAnchor + inPer) % ringN); if (src < 0) src += ringN;
            float sl = since < per ? l : ringL[(size_t) src], srr = since < per ? r : ringR[(size_t) src];
            const int edge = std::min (inPer, per - inPer); const float e = std::min (1.f, edge / (float) (0.0015 * sr));
            if (since >= per) { sl *= e; srr *= e; }
            l = l * (1 - stG) + sl * stG; r = r * (1 - stG) + srr * stG;
        }
        if (++ringPos >= ringN) ringPos = 0;
        ++absPos;
        // chorus : deux lignes modulées en opposition de phase
        chL[(size_t) chPos] = l; chR[(size_t) chPos] = r;
        chMixS += (float) (1 - std::exp (-1.0 / (0.01 * sr))) * ((fxOn && prm.chorusOn ? prm.chorusMix : 0.f) - chMixS);
        if (chMixS > 1e-4f)
        {
            chPh += prm.chorusRate / sr; if (chPh >= 1) chPh -= 1;
            const double base = 0.012 * sr, dep = 0.006 * sr * prm.chorusDepth;
            const double dl = base + dep * std::sin (2 * PI * chPh), dr = base + dep * std::sin (2 * PI * chPh + PI);
            auto tap = [&] (const std::vector<float>& b, double d) { double p = chPos - d; while (p < 0) p += chN; return rd (b, p); };
            const float wl = tap (chL, dl), wr = tap (chR, dr);
            l = l * (1 - .5f * chMixS) + wl * chMixS; r = r * (1 - .5f * chMixS) + wr * chMixS;
        }
        if (++chPos >= chN) chPos = 0;
        fxL[(size_t) i] = l; fxR[(size_t) i] = r;
    }
    // ---- somme + master (-3 dB internes, sécurité douce au-delà de 0 dBFS)
    const float mg = std::pow (10.f, (prm.masterDb - 3.f) / 20.f);
    double aL = 0, aR = 0;
    for (int i = 0; i < n; ++i)
    {
        masterS += sm * (mg - masterS);
        float l = (dryL[(size_t) i] + fxL[(size_t) i]) * masterS, r = (dryR[(size_t) i] + fxR[(size_t) i]) * masterS;
        auto safe = [] (float x) { const float a = std::abs (x); return a <= 0.95f ? x : std::copysign (0.95f + 0.05f * std::tanh ((a - 0.95f) / 0.05f), x); };
        l = safe (l); r = safe (r);
        if (! std::isfinite (l)) l = 0; if (! std::isfinite (r)) r = 0;
        outL[i] = l; outR[i] = r; aL += (double) l * l; aR += (double) r * r;
    }
    if (n > 0) { meter.outL.store ((float) std::sqrt (aL / n)); meter.outR.store ((float) std::sqrt (aR / n)); }
    if (running) { ppq += n * dBeat; if (! hostPlay) internalPpq = ppq; }
    else internalPpq = 0;
    meter.beat.store (ppq); meter.running.store (running);
    wasRunning = running;
}
} // namespace loopy
