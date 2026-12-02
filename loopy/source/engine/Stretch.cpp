#include "Stretch.h"
#include <algorithm>
#include <cmath>

namespace loopy
{
int loopLengthSamples (int bars, double bpm, double rate) { return std::max (1, (int) std::llround (bars * 4.0 * 60.0 / bpm * rate)); }

static float hermite (const std::vector<float>& x, double pos)
{
    const int n = (int) x.size(); if (n == 0) return 0.f;
    const int i = (int) std::floor (pos); const float t = (float) (pos - i);
    auto at = [&] (int k) { k %= n; if (k < 0) k += n; return x[(size_t) k]; };
    const float xm = at (i - 1), x0 = at (i), x1 = at (i + 1), x2 = at (i + 2);
    const float c1 = .5f * (x1 - xm), c2 = xm - 2.5f * x0 + 2.f * x1 - .5f * x2, c3 = .5f * (x2 - xm) + 1.5f * (x0 - x1);
    return ((c3 * t + c2) * t + c1) * t + x0;
}

// WSOLA circulaire : allonge/raccourcit `src` à `outLen` échantillons sans changer la hauteur
static Audio wsola (const Audio& src, int outLen, double rate)
{
    const int n = src.size();
    Audio out; out.l.assign ((size_t) outLen, 0.f); out.r.assign ((size_t) outLen, 0.f);
    if (n == 0) return out;
    if (outLen == n) { out = src; return out; }
    const int W = std::max (256, (int) (rate * 0.046)) & ~1, H = W / 2, S = std::max (32, (int) (rate * 0.010));   // fenêtre ~46 ms, recherche ±10 ms
    std::vector<float> win ((size_t) W), norm ((size_t) outLen + W, 0.f);
    for (int i = 0; i < W; ++i) win[(size_t) i] = 0.5f - 0.5f * std::cos (2 * 3.14159265358979 * i / W);
    std::vector<float> accL ((size_t) outLen + W, 0.f), accR ((size_t) outLen + W, 0.f);
    auto m = [&] (int k) { k %= n; if (k < 0) k += n; return 0.5f * (src.l[(size_t) k] + src.r[(size_t) k]); };
    const double ratio = (double) n / outLen;
    double prevSrc = 0; int prevStart = 0;
    for (int o = 0; o < outLen + H; o += H)
    {
        const int ideal = (int) std::llround (o * ratio);
        int best = ideal;
        if (o > 0)
        {
            // continuité naturelle : ce qui suivrait le grain précédent
            const int natural = prevStart + H;
            double bestC = -1e30;
            for (int d = -S; d <= S; d += 2)
            {
                const int cand = ideal + d; double c = 0, e = 1e-9;
                for (int k = 0; k < H; k += 4) { const float a = m (natural + k), b = m (cand + k); c += a * b; e += b * b; }
                c /= std::sqrt (e);
                if (c > bestC) { bestC = c; best = cand; }
            }
        }
        for (int k = 0; k < W; ++k)
        {
            const int oi = o + k; if (oi >= outLen + W) break;
            int si = (best + k) % n; if (si < 0) si += n;
            accL[(size_t) oi] += src.l[(size_t) si] * win[(size_t) k]; accR[(size_t) oi] += src.r[(size_t) si] * win[(size_t) k]; norm[(size_t) oi] += win[(size_t) k];
        }
        prevStart = best; prevSrc = ideal;
    }
    (void) prevSrc;
    // repli circulaire de la fin sur le début (la boucle se referme sans couture)
    for (int i = outLen; i < outLen + W; ++i) { accL[(size_t) (i - outLen)] += accL[(size_t) i]; accR[(size_t) (i - outLen)] += accR[(size_t) i]; norm[(size_t) (i - outLen)] += norm[(size_t) i]; }
    for (int i = 0; i < outLen; ++i)
    {
        const float g = norm[(size_t) i] > 1e-3f ? 1.f / norm[(size_t) i] : 0.f;
        out.l[(size_t) i] = accL[(size_t) i] * g; out.r[(size_t) i] = accR[(size_t) i] * g;
    }
    return out;
}

Audio stretchLoop (const Audio& src, double srcRate, double srcBpm, int srcBars, double hostBpm, double semis, double outRate)
{
    const int outLen = loopLengthSamples (srcBars, hostBpm, outRate);
    const double p = std::pow (2.0, semis / 12.0);
    // longueur intermédiaire (à srcRate) : la boucle dure p fois plus, puis on la relit p fois plus vite
    const int midLen = std::max (1, (int) std::llround (outLen * p * srcRate / outRate));
    Audio mid = wsola (src, midLen, srcRate);
    if (midLen == outLen) return mid;
    Audio out; out.l.resize ((size_t) outLen); out.r.resize ((size_t) outLen);
    const double step = (double) midLen / outLen;
    for (int i = 0; i < outLen; ++i) { const double pos = i * step; out.l[(size_t) i] = hermite (mid.l, pos); out.r[(size_t) i] = hermite (mid.r, pos); }
    return out;
}
} // namespace loopy
