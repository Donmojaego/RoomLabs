#include "SiflorEngine.h"
#include <algorithm>
#include <complex>

namespace sf
{
static float coef (float sr, float ms) { return std::exp (-1.f / (0.001f * ms * sr)); }
static float toDb (float x) { return 20.f * std::log10 (x + 1e-9f); }
static float specHz (float focus, int k) { return focus * std::pow (2.f, (k - 2.5f) * 0.5f); }   // bandes d'une demi-octave autour du Focus
constexpr float kSpecQ = 2.9f, kSplitQ = 0.9f, kDetQ = 1.2f;

static float gainComputer (float levelDb, float thr, float range)
{
    constexpr float W = 6.f;                      // genou doux de 6 dB : pas de déclenchement brutal
    const float over = levelDb - thr;
    float gr = over <= -W * 0.5f ? 0.f : over < W * 0.5f ? (over + W * 0.5f) * (over + W * 0.5f) / (2.f * W) : over;
    return std::min (range, gr * 0.9f);
}

void Engine::prepare (double sampleRate, int)
{
    sr = (float) sampleRate;
    atkEnv = coef (sr, 0.2f); relEnv = coef (sr, 15.f);
    atkGr = coef (sr, 0.6f); relGr = coef (sr, 70.f);
    for (int k = 0; k < kScanBands; ++k) { scanHz[k] = 2000.f * std::pow (7.f, k / (float) (kScanBands - 1)); scan[k].set (sr, scanHz[k], 4.f); }
    lastFocus = -1.f; cur = next; updateFilters(); reset();
    histLen = std::max (1, (int) (sr * 0.005f));
    for (int c = 0; c < 2; ++c) { hqIn[c].assign (kHqN, 0.f); hqOut[c].assign (kHqN, 0.f); hqRe[c].assign (kHqN, 0.f); hqIm[c].assign (kHqN, 0.f); }
    hqWin.resize (kHqN); hqGr.assign (kHqBins, 0.f); hqLvl.assign (kHqBins, -120.f); hqW.assign (kHqBins, 0.f);
    double wsum = 0;
    for (int i = 0; i < kHqN; ++i) { hqWin[(size_t) i] = 0.5f - 0.5f * std::cos (2.0 * 3.14159265358979 * i / kHqN); wsum += (double) hqWin[(size_t) i] * hqWin[(size_t) i]; }
    hqScale = (float) (kHqN / (wsum * kHqN / kHqHop) / kHqN);   // fenêtre d'analyse et de synthèse : somme des carrés recouverts = 1
    cosT.resize (kHqN / 2); sinT.resize (kHqN / 2); bitrev.resize (kHqN);
    for (int i = 0; i < kHqN / 2; ++i) { cosT[(size_t) i] = (float) std::cos (2 * 3.14159265358979 * i / kHqN); sinT[(size_t) i] = (float) std::sin (2 * 3.14159265358979 * i / kHqN); }
    for (int i = 0, bits = 11; i < kHqN; ++i) { int r = 0; for (int b = 0; b < bits; ++b) if (i & (1 << b)) r |= 1 << (bits - 1 - b); bitrev[(size_t) i] = r; }
    const float fr = 1.f / (0.001f * sr / kHqHop);
    hqAtk = std::exp (-fr / 1.5f); hqRel = std::exp (-fr / 80.f);   // suivi par trame : attaque 1,5 ms, retour 80 ms
    hqPos = hqCount = 0;
}

void Engine::fft (float* re, float* im, bool inverse)
{
    for (int i = 0; i < kHqN; ++i) { const int j = bitrev[(size_t) i]; if (j > i) { std::swap (re[i], re[j]); std::swap (im[i], im[j]); } }
    for (int len = 2; len <= kHqN; len <<= 1)
    {
        const int half = len / 2, step = kHqN / len;
        for (int i = 0; i < kHqN; i += len)
            for (int k = 0; k < half; ++k)
            {
                const float wr = cosT[(size_t) (k * step)], wi = inverse ? sinT[(size_t) (k * step)] : -sinT[(size_t) (k * step)];
                const float ar = re[i + k + half], ai = im[i + k + half];
                const float tr = ar * wr - ai * wi, ti = ar * wi + ai * wr;
                re[i + k + half] = re[i + k] - tr; im[i + k + half] = im[i + k] - ti; re[i + k] += tr; im[i + k] += ti;
            }
    }
}

void Engine::hqSample (float* x, float* y, int nc, float& grShown)
{
    float xd[2] = { 0, 0 };
    for (int c = 0; c < nc; ++c)
    {
        xd[c] = hqIn[(size_t) c][(size_t) hqPos];   // entrée d'il y a exactement kHqN échantillons, alignée avec la sortie
        hqIn[(size_t) c][(size_t) hqPos] = x[c];
        y[c] = hqOut[(size_t) c][(size_t) hqPos]; hqOut[(size_t) c][(size_t) hqPos] = 0.f;
    }
    hqPos = (hqPos + 1) % kHqN;
    if (++hqCount >= kHqHop) { hqCount = 0; hqFrame (nc); }
    for (int c = 0; c < nc; ++c) x[c] = xd[c];
    grShown = hqGrMax;
}

void Engine::hqFrame (int nc)
{
    const float binHz = sr / kHqN, f = std::clamp (cur.focusHz, 1000.f, sr * 0.42f);
    const float thr = cur.thresholdDb, range = std::max (0.f, cur.rangeDb);
    for (int c = 0; c < nc; ++c)
    {
        float* re = hqRe[(size_t) c].data(); float* im = hqIm[(size_t) c].data();
        for (int i = 0; i < kHqN; ++i) { re[i] = hqIn[(size_t) c][(size_t) ((hqPos + i) % kHqN)] * hqWin[(size_t) i]; im[i] = 0.f; }
        fft (re, im, false);
    }
    // niveau par composante (lien stéréo), lissé sur ±2 cases ; pondération de la zone sifflante autour du Focus
    const float norm = 2.f / (0.5f * kHqN);   // amplitude d'un sinus à fenêtre de Hann
    double pBand = 0, pAll = 0;
    for (int k = 0; k < kHqBins; ++k)
    {
        float m2 = 0;
        for (int c = 0; c < nc; ++c) m2 = std::max (m2, hqRe[(size_t) c][(size_t) k] * hqRe[(size_t) c][(size_t) k] + hqIm[(size_t) c][(size_t) k] * hqIm[(size_t) c][(size_t) k]);
        hqLvl[(size_t) k] = m2;
        const float hz = k * binHz, oct = std::log2 (std::max (hz, 1.f) / f);
        float w = std::exp (-0.5f * (oct / 0.55f) * (oct / 0.55f));   // bande d'environ ±1 octave autour du Focus
        if (hz < 2000.f) w *= std::clamp ((hz - 1200.f) / 800.f, 0.f, 1.f);   // voyelles et corps de la voix protégés
        hqW[(size_t) k] = w;
        pAll += m2; pBand += m2 * w;
    }
    // protection : la sifflante doit dominer (énergie de la zone ≥ 15 % du total), sinon c'est une voyelle brillante
    const float ratio = (float) (pBand / (pAll + 1e-20));
    const float sel = std::clamp ((ratio - 0.08f) / 0.17f, 0.f, 1.f);
    const float bandDb = 10.f * std::log10 ((float) pBand * norm * norm * 0.5f + 1e-20f) + 3.f;
    float tBand = gainComputer (bandDb, thr, range) * sel;
    hqGrMax = 0;
    for (int k = 0; k < kHqBins; ++k)
    {
        float t;
        if (cur.mode == 2)
        {   // Spectral : chaque composante selon son propre niveau (lissé ±2 cases)
            float s = 0; int cnt = 0;
            for (int j = std::max (0, k - 2); j <= std::min (kHqBins - 1, k + 2); ++j) { s += hqLvl[(size_t) j]; ++cnt; }
            const float db = 10.f * std::log10 (s / cnt * norm * norm + 1e-20f) + 12.f;   // +12 dB : seuil comparable aux autres modes
            t = gainComputer (db, thr, range) * hqW[(size_t) k] * sel;
        }
        else if (cur.mode == 1) t = tBand;   // Wide : tout le spectre
        else t = tBand * hqW[(size_t) k];                                        // Split : la zone autour du Focus
        float& g = hqGr[(size_t) k];
        g = t > g ? hqAtk * g + (1 - hqAtk) * t : hqRel * g + (1 - hqRel) * t;
        hqGrMax = std::max (hqGrMax, g);
    }
    for (int c = 0; c < nc; ++c)
    {
        float* re = hqRe[(size_t) c].data(); float* im = hqIm[(size_t) c].data();
        for (int k = 0; k < kHqBins; ++k)
        {
            const float gl = std::pow (10.f, -hqGr[(size_t) k] / 20.f);
            re[k] *= gl; im[k] *= gl;
            if (k > 0 && k < kHqN / 2) { re[kHqN - k] = re[k]; im[kHqN - k] = -im[k]; }
        }
        fft (re, im, true);
        auto& o = hqOut[(size_t) c];
        for (int i = 0; i < kHqN; ++i) o[(size_t) ((hqPos + i) % kHqN)] += re[i] * hqWin[(size_t) i] * hqScale;
    }
}

void Engine::reset()
{
    for (int c = 0; c < 2; ++c) { det[c].reset(); band[c].reset(); for (auto& s : spec) s[c].reset(); }
    for (auto& s : scan) s.reset();
    env = grSm = fullEnv = 0; std::fill (std::begin (specEnv), std::end (specEnv), 0.f); std::fill (std::begin (specGr), std::end (specGr), 0.f);
    std::fill (std::begin (scanEnv), std::end (scanEnv), 0.f); std::fill (std::begin (scanAcc), std::end (scanAcc), 0.0); scanTotal = 0;
    for (int c = 0; c < 2; ++c) { std::fill (hqIn[c].begin(), hqIn[c].end(), 0.f); std::fill (hqOut[c].begin(), hqOut[c].end(), 0.f); }
    std::fill (hqGr.begin(), hqGr.end(), 0.f); hqPos = hqCount = 0;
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

        if (cur.hq) hqSample (x, y, nc, grShown);   // Aigle royal (x devient l'entrée retardée, pour Delta et les mesures)
        else if (cur.mode == 1)        // Wide : tout le signal baisse pendant la sifflante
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

        if (cur.mode != 0 || cur.hq) for (int c = 0; c < nc; ++c) band[c].bp (x[c]);   // garde l'état chaud pour un changement de mode sans clic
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
