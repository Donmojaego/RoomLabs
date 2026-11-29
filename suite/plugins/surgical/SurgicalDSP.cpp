#include "SurgicalDSP.h"
#include <algorithm>
#include <cmath>

namespace rl::sx
{
namespace { constexpr double PI = 3.14159265358979323846; }

std::array<int, 4> permutation (int index)
{
    std::array<int, 4> p { 0, 1, 2, 3 }; index = std::clamp (index, 0, 23);
    for (int i = 0; i < index; ++i) std::next_permutation (p.begin(), p.end());
    return p;
}

float Engine::Bq::run (int c, float x)
{
    const double y = b0 * x + z[c][0]; z[c][0] = b1 * x - a1 * y + z[c][1]; z[c][1] = b2 * x - a2 * y; return (float) y;
}

static void rbj (double sr, int type, double f, double q, double db, double& b0, double& b1, double& b2, double& a1, double& a2)
{
    const double A = std::pow (10.0, db / 40), w = 2 * PI * std::clamp (f, 10.0, sr * 0.45) / sr, cw = std::cos (w), sw = std::sin (w), al = sw / (2 * q);
    double B0, B1, B2, A0, A1, A2;
    if (type == 0) { B0 = (1 + cw) / 2; B1 = -(1 + cw); B2 = B0; A0 = 1 + al; A1 = -2 * cw; A2 = 1 - al; }                      // passe-haut
    else if (type == 1) { B0 = 1 + al * A; B1 = -2 * cw; B2 = 1 - al * A; A0 = 1 + al / A; A1 = -2 * cw; A2 = 1 - al / A; }      // cloche
    else { const double s = 2 * std::sqrt (A) * al; const bool lo = type == 2;                                                    // plateaux
        if (lo) { B0 = A * ((A + 1) - (A - 1) * cw + s); B1 = 2 * A * ((A - 1) - (A + 1) * cw); B2 = A * ((A + 1) - (A - 1) * cw - s); A0 = (A + 1) + (A - 1) * cw + s; A1 = -2 * ((A - 1) + (A + 1) * cw); A2 = (A + 1) + (A - 1) * cw - s; }
        else { B0 = A * ((A + 1) + (A - 1) * cw + s); B1 = -2 * A * ((A - 1) + (A + 1) * cw); B2 = A * ((A + 1) + (A - 1) * cw - s); A0 = (A + 1) - (A - 1) * cw + s; A1 = 2 * ((A - 1) - (A + 1) * cw); A2 = (A + 1) - (A - 1) * cw - s; } }
    b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0;
}

void Engine::eqDesign()
{
    auto set = [&] (Bq& b, int t, double f, double q, double db) { rbj (sr, t, f, q, db, b.b0, b.b1, b.b2, b.a1, b.a2); };
    set (eq[0], 0, prm.hpHz, 0.707, 0); set (eq[1], 2, 100, 0.707, prm.lowDb); set (eq[2], 1, 400, 1.0, prm.lowMidDb);
    set (eq[3], 1, 3000, 1.0, prm.highMidDb); set (eq[4], 3, 10000, 0.707, prm.highDb);
    eqFor = prm; eqInit = true;
}

void Engine::prepare (double s, int maxBlock)
{
    sr = s; nDc.prepare (sr, 2); nDn.prepare (sr, 2);
    for (int c = 0; c < 2; ++c) { la[c].assign (kLookahead, 0.f); dry[c].assign ((size_t) latency(), 0.f); tmp[c].assign ((size_t) std::max (1, maxBlock), 0.f); }
    gReq.assign (kLookahead, 1.f);
    // pondération K (approchée) : plateau aigu +4 dB à 1,5 kHz puis passe-haut 38 Hz
    rbj (sr, 3, 1500, 0.707, 4.0, kw[0].b0, kw[0].b1, kw[0].b2, kw[0].a1, kw[0].a2);
    rbj (sr, 0, 38, 0.5, 0, kw[1].b0, kw[1].b1, kw[1].b2, kw[1].a1, kw[1].a2);
    reset();
}

void Engine::reset()
{
    nDc.reset(); nDn.reset();
    for (auto& b : eq) for (auto& z : b.z) z[0] = z[1] = 0;
    for (auto& b : kw) for (auto& z : b.z) z[0] = z[1] = 0;
    for (int c = 0; c < 2; ++c) { std::fill (la[c].begin(), la[c].end(), 0.f); std::fill (dry[c].begin(), dry[c].end(), 0.f); }
    std::fill (gReq.begin(), gReq.end(), 1.f); laPos = dryPos = 0; limG = 1; msK = 0; lgS = 1;
    curOrder = prm.order; pendingOrder = -1; orderG = 1; flush = 0; cmpS = prm.compare ? 1.f : 0.f; eqInit = false;
}

void Engine::runBlock (int b, float* const* io, int n)
{
    const bool on = prm.on[(size_t) b];
    switch (b)
    {
        case DeClick: { rl::nt::Params q; q.dnOn = false; q.dpOn = false; q.hum = 0; q.dcOn = on; q.dcSens = prm.dcSens; nDc.setParams (q); nDc.process (io, 2, n);
                        meter.clicksPerSec.store (nDc.meter.clicksPerSec.load()); break; }
        case Denoise: { rl::nt::Params q; q.dcOn = false; q.dpOn = false; q.dnOn = on; q.hum = on ? prm.hum : 0; q.dnAmount = prm.dnAmount; q.dnSens = prm.dnSens; nDn.setParams (q); nDn.process (io, 2, n);
                        meter.dnRedDb.store (nDn.meter.reductionDb.load()); break; }
        case Eq:
        {
            if (! eqInit || prm.hpHz != eqFor.hpHz || prm.lowDb != eqFor.lowDb || prm.lowMidDb != eqFor.lowMidDb || prm.highMidDb != eqFor.highMidDb || prm.highDb != eqFor.highDb) eqDesign();
            if (! on) break;
            for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) { float x = io[c][i]; if (prm.hpHz > 20.5f) x = eq[0].run (c, x); for (int k = 1; k < 5; ++k) x = eq[(size_t) k].run (c, x); io[c][i] = x; }
            break;
        }
        case Loudness:
        {
            // mesure (pondération K, fenêtre ~400 ms) → gain lent (±12 dB, porte à -60 LUFS) → limiteur à anticipation
            const double aM = 1 - std::exp (-1.0 / (0.4 * sr)); const float aG = (float) (1 - std::exp (-1.0 / (2.0 * sr))), rel = (float) (1 - std::exp (-1.0 / (0.05 * sr)));
            const float ceil = std::pow (10.f, prm.ceilingDb / 20.f);
            float grMin = 1;
            for (int i = 0; i < n; ++i)
            {
                const float l = io[0][i], r = io[1][i];
                const float kl = kw[1].run (0, kw[0].run (0, l)), kr = kw[1].run (1, kw[0].run (1, r));
                msK += aM * ((double) kl * kl + (double) kr * kr - msK);
                const float lufs = (float) (-0.691 + 10 * std::log10 (msK + 1e-12));
                float tgt = 1;
                if (on && lufs > -60) tgt = std::pow (10.f, std::clamp (prm.targetLufs - lufs, -12.f, 12.f) / 20.f);
                lgS += aG * (tgt - lgS);
                const float gl = l * lgS, gr = r * lgS;
                // limiteur : gain requis sur la fenêtre d'anticipation
                const float pk = std::max (std::abs (gl), std::abs (gr));
                gReq[(size_t) laPos] = on && pk > ceil ? ceil / pk : 1.f;
                float need = 1; for (float v : gReq) need = std::min (need, v);
                limG = need < limG ? need : limG + rel * (need - limG);
                const float ol = la[0][(size_t) laPos], orr = la[1][(size_t) laPos];
                la[0][(size_t) laPos] = gl; la[1][(size_t) laPos] = gr; laPos = (laPos + 1) % kLookahead;
                io[0][i] = on ? std::clamp (ol * limG, -ceil, ceil) : ol; io[1][i] = on ? std::clamp (orr * limG, -ceil, ceil) : orr;
                grMin = std::min (grMin, limG);
                if (i == n - 1) meter.lufs.store (lufs);
            }
            meter.loudGainDb.store (20 * std::log10 (lgS)); meter.limGrDb.store (20 * std::log10 (grMin));
            break;
        }
        default: break;
    }
}

void Engine::process (float* const* io, int numCh, int n)
{
    n = std::min (n, (int) tmp[0].size());
    float* w[2] = { tmp[0].data(), tmp[1].data() };
    double aIn = 0, aOut = 0;
    for (int i = 0; i < n; ++i) { w[0][i] = io[0][i]; w[1][i] = numCh > 1 ? io[1][i] : io[0][i]; if (! std::isfinite (w[0][i])) w[0][i] = 0; if (! std::isfinite (w[1][i])) w[1][i] = 0; aIn += (double) w[0][i] * w[0][i]; }
    if (prm.order != curOrder && pendingOrder < 0) pendingOrder = prm.order;
    const auto ord = permutation (curOrder);
    for (int k = 0; k < 4; ++k) runBlock (ord[(size_t) k], w, n);
    const float og = std::pow (10.f, prm.outDb / 20.f), fInc = (float) (1.0 / (0.01 * sr)), cInc = (float) (1.0 / (0.02 * sr));
    const int L = (int) dry[0].size();
    for (int i = 0; i < n; ++i)
    {
        // permutation : fondu vers 0, bascule, remontée
        if (pendingOrder >= 0) { orderG -= fInc; if (orderG <= 0) { orderG = 0; curOrder = pendingOrder; pendingOrder = -1; flush = latency(); } }
        else if (flush > 0) --flush;   // le contenu des blocs déplacés se vide avant de rouvrir
        else orderG = std::min (1.f, orderG + fInc);
        cmpS = prm.compare ? std::min (1.f, cmpS + cInc) : std::max (0.f, cmpS - cInc);
        for (int c = 0; c < 2; ++c)
        {
            const float d = dry[c][(size_t) dryPos]; dry[c][(size_t) dryPos] = c == 0 ? io[0][i] : (numCh > 1 ? io[1][i] : io[0][i]);
            const float wet = w[c][i] * orderG * og;
            float y = wet * (1 - cmpS) + (std::isfinite (d) ? d : 0.f) * cmpS;
            if (! std::isfinite (y)) y = 0;
            if (c < numCh) io[c][i] = y;
        }
        if (++dryPos >= L) dryPos = 0;
        aOut += (double) io[0][i] * io[0][i];
    }
    if (n > 0) { meter.inDb.store ((float) (10 * std::log10 (aIn / n + 1e-12))); meter.outDb.store ((float) (10 * std::log10 (aOut / n + 1e-12))); }
}
} // namespace rl::sx
