#include "SiflorEngine.h"
#include <algorithm>
#include <complex>

namespace sf
{
static float coef (float sr, float ms) { return std::exp (-1.f / (0.001f * ms * sr)); }
static float toDb (float x) { return 20.f * std::log10 (x + 1e-9f); }
static float specHz (float focus, int k) { return focus * std::pow (2.f, (k - 2.5f) * 0.5f); }   // bandes d'une demi-octave autour du Focus
constexpr float kSpecQ = 2.9f, kSplitQ = 0.9f, kDetQ = 1.2f;

void Engine::prepare (double sampleRate, int)
{
    sr = (float) sampleRate;
    atkEnv = coef (sr, 0.2f); relEnv = coef (sr, 15.f);
    atkGr = coef (sr, 0.6f); relGr = coef (sr, 70.f);
    for (int k = 0; k < kScanBands; ++k) { scanHz[k] = 2000.f * std::pow (7.f, k / (float) (kScanBands - 1)); scan[k].set (sr, scanHz[k], 4.f); }
    lastFocus = -1.f; cur = next; updateFilters(); reset();
    histLen = std::max (1, (int) (sr * 0.005f));
}

void Engine::reset()
{
    for (int c = 0; c < 2; ++c) { det[c].reset(); band[c].reset(); for (auto& s : spec) s[c].reset(); }
    for (auto& s : scan) s.reset();
    env = grSm = fullEnv = 0; std::fill (std::begin (specEnv), std::end (specEnv), 0.f); std::fill (std::begin (specGr), std::end (specGr), 0.f);
    std::fill (std::begin (scanEnv), std::end (scanEnv), 0.f); std::fill (std::begin (scanAcc), std::end (scanAcc), 0.0); scanTotal = 0;
}

void Engine::updateFilters()
{
    const float f = std::clamp (cur.focusHz, 1000.f, sr * 0.42f);
    for (int c = 0; c < 2; ++c)
    {
        det[c].set (sr, f, kDetQ); band[c].set (sr, f, kSplitQ);
        for (int k = 0; k < kSpecBands; ++k) spec[k][c].set (sr, specHz (f, k), kSpecQ);
    }
    // normalisation : la somme des 6 passe-bandes vaut 1 au centre (atténuation totale = trou propre, pas de bosse)
    std::complex<double> sum = 0;
    for (int k = 0; k < kSpecBands; ++k)
    {
        const double w = std::tan (3.14159265358979 * f / sr) / std::tan (3.14159265358979 * std::min ((double) specHz (f, k), sr * 0.45) / sr);
        const std::complex<double> s (0, w); const double kk = 1.0 / kSpecQ;
        sum += kk * s / (s * s + kk * s + 1.0);
    }
    specNorm = (float) (1.0 / std::max (0.3, std::abs (sum)));
    lastFocus = cur.focusHz;
}

static float gainComputer (float levelDb, float thr, float range)
{
    constexpr float W = 6.f;                      // genou doux de 6 dB : pas de déclenchement brutal
    const float over = levelDb - thr;
    float gr = over <= -W * 0.5f ? 0.f : over < W * 0.5f ? (over + W * 0.5f) * (over + W * 0.5f) / (2.f * W) : over;
    return std::min (range, gr * 0.9f);
}

void Engine::process (const float* const* in, int nIn, float* const* out, int nOut, int n)
{
    cur = next;
    if (std::abs (cur.focusHz - lastFocus) > 0.5f) updateFilters();
    if (scanClear) { std::fill (std::begin (scanAcc), std::end (scanAcc), 0.0); scanTotal = 0; scanClear = false; }
    const int nc = std::clamp (nIn, 1, 2);
    const float thr = cur.thresholdDb, range = std::max (0.f, cur.rangeDb);
    float blockGrMax = 0, inPk = 0, outPk = 0;
    int rp = meter.ringPos.load (std::memory_order_relaxed), hp = meter.histPos.load (std::memory_order_relaxed);

    for (int i = 0; i < n; ++i)
    {
        float x[2] = { in[0][i], in[nc > 1 ? 1 : 0][i] }, y[2];
        // --- détection (lien stéréo)
        float d = 0;
        for (int c = 0; c < nc; ++c) d = std::max (d, std::abs (det[c].bp (x[c])));
        env = d > env ? atkEnv * env + (1 - atkEnv) * d : relEnv * env + (1 - relEnv) * d;
        const float target = gainComputer (toDb (env), thr, range);
        grSm = target > grSm ? atkGr * grSm + (1 - atkGr) * target : relGr * grSm + (1 - relGr) * target;
        const float g = std::pow (10.f, -grSm / 20.f);
        float grShown = grSm;

        if (cur.mode == 1)        // Wide : tout le signal baisse pendant la sifflante
            for (int c = 0; c < nc; ++c) y[c] = x[c] * g;
        else if (cur.mode == 2)   // Spectral : chaque demi-octave autour du Focus est atténuée selon sa propre énergie
        {
            float bp[kSpecBands][2]; float gk[kSpecBands]; grShown = 0;
            for (int k = 0; k < kSpecBands; ++k)
            {
                float m = 0;
                for (int c = 0; c < nc; ++c) { bp[k][c] = spec[k][c].bp (x[c]); m = std::max (m, std::abs (bp[k][c])); }
                specEnv[k] = m > specEnv[k] ? atkEnv * specEnv[k] + (1 - atkEnv) * m : relEnv * specEnv[k] + (1 - relEnv) * m;
                const float t = gainComputer (toDb (specEnv[k]), thr, range);
                specGr[k] = t > specGr[k] ? atkGr * specGr[k] + (1 - atkGr) * t : relGr * specGr[k] + (1 - relGr) * t;
                gk[k] = std::pow (10.f, -specGr[k] / 20.f); grShown = std::max (grShown, specGr[k]);
            }
            for (int c = 0; c < nc; ++c)
            {
                float acc = 0;
                for (int k = 0; k < kSpecBands; ++k) acc += (gk[k] - 1.f) * bp[k][c];
                y[c] = x[c] + specNorm * acc;
            }
        }
        else                      // Split : seule la bande ciblée est réduite (x = reste + bande, reconstruction exacte)
            for (int c = 0; c < nc; ++c) y[c] = x[c] + (g - 1.f) * band[c].bp (x[c]);

        if (cur.mode != 0) for (int c = 0; c < nc; ++c) band[c].bp (x[c]);   // garde l'état chaud pour un changement de mode sans clic
        if (cur.delta) for (int c = 0; c < nc; ++c) y[c] = x[c] - y[c];     // Delta : on n'entend que ce qui est retiré
        if (nc == 1) y[1] = y[0];
        out[0][i] = y[0]; if (nOut > 1) out[1][i] = y[1];

        // --- balayage de la zone sifflante (aide au réglage du Focus)
        const float xm = 0.5f * (x[0] + x[nc - 1]), ax = std::abs (xm);
        fullEnv = ax > fullEnv ? 0.9f * fullEnv + 0.1f * ax : 0.9995f * fullEnv + 0.0005f * ax;
        float hf = 0;
        for (int k = 0; k < kScanBands; ++k) { const float b = std::abs (scan[k].bp (xm)); scanEnv[k] = std::max (b, 0.999f * scanEnv[k]); hf += scanEnv[k] * scanEnv[k]; }
        if (fullEnv > 0.003f && hf > 0.15f * fullEnv * fullEnv)
        {   // moment sifflant : l'énergie aiguë domine
            for (int k = 0; k < kScanBands; ++k) scanAcc[k] += scanEnv[k] * scanEnv[k];
            scanTotal += 1;
        }

        // --- télémétrie
        const float ym = 0.5f * (out[0][i] + out[nOut > 1 ? 1 : 0][i]);
        meter.ringIn[rp] = xm; meter.ringOut[rp] = ym; rp = (rp + 1) & (kRing - 1);
        blockGrMax = std::max (blockGrMax, grShown); inPk = std::max (inPk, ax); outPk = std::max (outPk, std::abs (ym));
        histGrMax = std::max (histGrMax, grShown); histInMax = std::max (histInMax, ax);
        const bool active = grShown > 0.5f; if (active && ! wasActive) atkFlag = true; wasActive = active;
        if (++histCount >= histLen)
        {
            meter.histGr[hp] = histGrMax; meter.histIn[hp] = histInMax; meter.histAtk[hp] = atkFlag ? 1 : 0;
            hp = (hp + 1) % kHist; histCount = 0; histGrMax = histInMax = 0; atkFlag = false;
        }
    }
    for (int c = nOut > 1 ? 2 : 1; c < nOut; ++c) std::fill (out[c], out[c] + n, 0.f);
    meter.ringPos.store (rp, std::memory_order_release); meter.histPos.store (hp, std::memory_order_release);
    meter.grDb.store (blockGrMax);
    float pk = meter.grPk.load(); if (blockGrMax > pk) meter.grPk.store (blockGrMax);
    meterIn = std::max (inPk, meterIn * 0.9f); meterOut = std::max (outPk, meterOut * 0.9f);
    meter.in.store (meterIn); meter.out.store (meterOut);
    if (scanTotal > 0)
    {
        int best = 0; for (int k = 1; k < kScanBands; ++k) if (scanAcc[k] > scanAcc[best]) best = k;
        // interpolation parabolique sur l'échelle logarithmique
        float f = scanHz[best];
        if (best > 0 && best < kScanBands - 1)
        {
            const double a = scanAcc[best - 1], b = scanAcc[best], c = scanAcc[best + 1], den = a - 2 * b + c;
            const double off = std::abs (den) > 1e-12 ? 0.5 * (a - c) / den : 0.0;
            f = (float) (scanHz[best] * std::pow (7.0, std::clamp (off, -0.5, 0.5) / (kScanBands - 1)));
        }
        meter.suggestHz.store (f); meter.suggestConf.store ((int) std::min (100.0, 100.0 * scanTotal / (sr * 0.4)));
    }
}
} // namespace sf
