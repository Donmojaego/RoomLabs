#include "LimiterEngine.h"
#include <algorithm>

namespace rl7 {

static constexpr double kPi = 3.14159265358979323846;
static inline float dbToLin (float d) { return std::pow (10.f, d / 20.f); }
static inline float linToDb (float g) { return g > 1e-9f ? 20.f * std::log10 (g) : -180.f; }

// ---------------------------------------------------------------- suréchantillonneur 8× (sinus cardinal fenêtré, 32 points par phase)
namespace {
constexpr int kTaps = 32, kPh = 8;
struct Polyphase
{
    float h[kPh - 1][kTaps];
    Polyphase()
    {
        for (int ph = 1; ph < kPh; ++ph)
        {
            double sum = 0; const double frac = (double) ph / kPh;
            for (int k = 0; k < kTaps; ++k)
            {
                const double t = (k - (kTaps / 2 - 1)) - frac;   // échantillons autour du point interpolé (entre x[15] et x[16])
                const double sinc = std::abs (t) < 1e-9 ? 1.0 : std::sin (kPi * t) / (kPi * t);
                const double w = 0.42 + 0.5 * std::cos (kPi * t / 16.5) + 0.08 * std::cos (2 * kPi * t / 16.5);   // Blackman
                h[ph - 1][k] = (float) (sinc * w); sum += sinc * w;
            }
            for (int k = 0; k < kTaps; ++k) h[ph - 1][k] = (float) (h[ph - 1][k] / sum);
        }
    }
};
const Polyphase& poly() { static Polyphase p; return p; }

struct ModeShape { float kneeDb, attackMs, relMul; bool programDependent; };
ModeShape shape (Mode m)
{
    switch (m)
    {
        case Mode::Analog:  return { 4.0f, 4.0f, 1.25f, false };   // genou large, attaque la plus douce, retour un peu plus lent
        case Mode::Optical: return { 2.5f, 3.0f, 1.00f, true  };   // retour dépendant du programme (plus long après une longue réduction)
        case Mode::Electro: return { 1.0f, 1.5f, 0.70f, false };   // réaction plus rapide et régulière
        case Mode::Digital: return { 0.3f, 0.8f, 1.00f, false };   // contrôle des crêtes le plus précis
        case Mode::L7: default: return { 1.5f, 2.0f, 1.00f, false };
    }
}
}

float Engine::truePeak4 (float* hst, float x) const
{
    for (int i = 0; i < kTaps - 1; ++i) hst[i] = hst[i + 1];
    hst[kTaps - 1] = x;
    float pk = std::abs (hst[kTaps / 2 - 1]);
    const auto& P = poly();
    for (int ph = 0; ph < kPh - 1; ++ph) { float y = 0; for (int k = 0; k < kTaps; ++k) y += P.h[ph][k] * hst[k]; pk = std::max (pk, std::abs (y)); }
    return pk;                                      // crête autour de l'échantillon x[n-16]
}

void Engine::prepare (double sampleRate, int, int numChannels)
{
    sr = sampleRate > 1000 ? sampleRate : 48000; chans = numChannels;
    la = (int) std::ceil (kLookaheadMs * 0.001 * sr);
    dL.assign ((size_t) la, 0.f); dR.assign ((size_t) la, 0.f); req.assign ((size_t) la + 1, 1.f);
    const int maxA = (int) std::ceil (0.0045 * sr) + 2;
    qIdx.assign ((size_t) maxA + 2, 0); qVal.assign ((size_t) maxA + 2, 1.f);
    box.assign ((size_t) maxA + 2, 1.f);
    loud.prepare (sr); loudIn.prepare (sr);
    reset();
}

void Engine::reset()
{
    std::fill (dL.begin(), dL.end(), 0.f); std::fill (dR.begin(), dR.end(), 0.f); std::fill (req.begin(), req.end(), 1.f);
    hL.fill (0.f); hR.fill (0.f); oL.fill (0.f); oR.fill (0.f);
    dW = 0; qHead = qTail = 0; tIdx = 0; std::fill (box.begin(), box.end(), 1.f); boxW = 0; boxLen = 1; boxSum = 1;
    env = slowEnv = 1.f; heldMs = 0;
    inG = dbToLin (prm.inputDb); ceilG = dbToLin (prm.ceilingDbtp); loudG = 1.f;
    loud.reset(); loudIn.reset();
    meters.grDb = 0.f; meters.loudGainDb = 0.f;
}

void Engine::process (float* l, float* r, int n)
{
    const bool stereo = r != nullptr;
    const ModeShape ms = shape (prm.mode);
    const int A = std::clamp ((int) std::lround (ms.attackMs * 0.001 * sr), 1, (int) box.size() - 2);
    const int D = std::max (0, la - (kTaps / 2 - 1) - A);                       // alignement : le gain arrive exactement avec son échantillon
    const float sm = 1.f - std::exp (-1.f / (float) (0.02 * sr)); // lissage des commandes (20 ms)
    const float tIn = dbToLin (prm.inputDb), tCeil = dbToLin (prm.ceilingDbtp);
    const float relS = std::max (1.f, prm.releaseMs * ms.relMul) * 0.001f * (float) sr;
    const float kneeDb = ms.kneeDb;
    float maxGr = 0.f, inPk = 0.f, outPk = 0.f, outTp = 0.f;
    // loudness (L701) : correction lente et plafonnée, mesurée avant le limiteur
    const float maxCorr = 12.f, slewDbPerSample = (float) (1.5 / sr);
    float loudGainDb = linToDb (loudG);

    if (A != boxLen) { boxLen = A; boxSum = 0; for (int k = 0; k < A; ++k) { box[(size_t) k] = env; boxSum += env; } boxW = 0; }

    for (int i = 0; i < n; ++i)
    {
        inG += sm * (tIn - inG); ceilG += sm * (tCeil - ceilG);
        float xl = l[i] * inG, xr = stereo ? r[i] * inG : xl;
        inPk = std::max (inPk, std::max (std::abs (xl), std::abs (xr)));

        if (withLoudness)
        {
            loudIn.push (xl, xr);
            if (prm.loudnessOn && loudIn.shortTerm() > -50.f)
            {
                const float want = std::clamp (prm.targetLufs - loudIn.shortTerm(), -maxCorr, maxCorr);
                loudGainDb += std::clamp (want - loudGainDb, -slewDbPerSample, slewDbPerSample);
            }
            else if (! prm.loudnessOn) loudGainDb += std::clamp (0.f - loudGainDb, -slewDbPerSample * 4, slewDbPerSample * 4);
            loudG = dbToLin (loudGainDb); xl *= loudG; xr *= loudG;
        }

        // 1. détection true peak (liée : le canal le plus exigeant commande les deux)
        const float pk = std::max (truePeak4 (hL.data(), xl), stereo ? truePeak4 (hR.data(), xr) : 0.f);
        // 2. réduction requise avec genou doux entièrement sous le plafond : la sortie ne dépasse jamais OUTPUT
        float g = 1.f;
        if (pk > 1e-9f)
        {
            // marge interne de 0,25 dB : la modulation de gain elle-même crée de petites crêtes inter-échantillons
            const float over = linToDb (pk) - linToDb (ceilG) + 0.25f;
            float gr = 0.f;
            if (over >= kneeDb) gr = over;
            else if (over > -kneeDb) gr = std::max (over, (over + kneeDb) * (over + kneeDb) / (4.f * kneeDb));
            g = dbToLin (-gr);
        }
        // 3. alignement (retard D), puis minimum glissant sur la fenêtre d'attaque A
        req[(size_t) dW] = g;
        const int rd = (dW - D + (int) req.size()) % (int) req.size();
        const float gd = req[(size_t) rd];
        const int cap = (int) qIdx.size();
        while (qTail != qHead && qVal[(size_t) ((qTail - 1 + cap) % cap)] >= gd) qTail = (qTail - 1 + cap) % cap;
        qIdx[(size_t) qTail] = tIdx; qVal[(size_t) qTail] = gd; qTail = (qTail + 1) % cap;
        while (qIdx[(size_t) qHead] <= tIdx - A) qHead = (qHead + 1) % cap;
        const float m = qVal[(size_t) qHead];
        ++tIdx;
        // 4. retour (RELEASE) : descente immédiate (l'attaque est assurée par la moyenne), remontée exponentielle
        if (m < env) { env = m; }
        else
        {
            float rs = relS;
            if (ms.programDependent) rs *= 0.6f + 0.9f * std::min (1.f, heldMs / 600.f);   // OPTICAL
            env += (m - env) * (1.f - std::exp (-1.f / rs));
        }
        if (env < 0.995f) heldMs += 1000.f / (float) sr; else heldMs = std::max (0.f, heldMs - 2000.f / (float) sr);
        // 5. attaque douce : moyenne glissante sur A échantillons (toujours ≤ au besoin de l'échantillon concerné)
        boxSum += env - box[(size_t) boxW]; box[(size_t) boxW] = env; boxW = (boxW + 1) % boxLen;
        const float gain = (float) std::min (1.0, boxSum / boxLen);
        // 6. application au signal retardé (latence la)
        const float yl = dL[(size_t) dW] * gain, yr = dR[(size_t) dW] * gain;
        dL[(size_t) dW] = xl; dR[(size_t) dW] = xr; dW = (dW + 1) % (int) dL.size();
        maxGr = std::max (maxGr, -linToDb (gain));
        // 7. étage de sécurité : n'agit que sur un résidu au-dessus du plafond (genou de 0,1 dB)
        auto safe = [c = ceilG] (float v) { const float a = std::abs (v); if (a <= c * 0.989f) return v; const float k = c * 0.011f; return std::copysign (c * 0.989f + k * std::tanh ((a - c * 0.989f) / k), v); };
        float ol = safe (yl), orr = safe (yr);
        if (! std::isfinite (ol)) ol = 0.f;
        if (! std::isfinite (orr)) orr = 0.f;
        outTp = std::max (outTp, std::max (truePeak4 (oL.data(), ol), stereo ? truePeak4 (oR.data(), orr) : 0.f));
        outPk = std::max (outPk, std::max (std::abs (ol), std::abs (orr)));
        l[i] = ol; if (stereo) r[i] = orr;
        loud.push (ol, stereo ? orr : ol);
    }
    meters.grDb = maxGr; meters.inPeakDb = linToDb (inPk); meters.outPeakDb = linToDb (outPk); meters.outTpDb = linToDb (outTp);
    meters.momentary = loud.momentary(); meters.shortTerm = loud.shortTerm(); meters.integrated = loud.integrated(); meters.loudGainDb = loudGainDb;
}

// ---------------------------------------------------------------- mesure BS.1770
void LoudnessMeter::prepare (double s)
{
    sr = s; hop = (int) std::lround (sr * 0.1);
    // pondération K (coefficients analytiques de la recommandation, valables à toute fréquence)
    { const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
      const double K = std::tan (kPi * f0 / sr), Vh = std::pow (10.0, G / 20.0), Vb = std::pow (Vh, 0.4996667741545416);
      const double a0 = 1.0 + K / Q + K * K;
      shelf.b0 = (Vh + Vb * K / Q + K * K) / a0; shelf.b1 = 2.0 * (K * K - Vh) / a0; shelf.b2 = (Vh - Vb * K / Q + K * K) / a0;
      shelf.a1 = 2.0 * (K * K - 1.0) / a0; shelf.a2 = (1.0 - K / Q + K * K) / a0; }
    { const double f0 = 38.13547087602444, Q = 0.5003270373238773, K = std::tan (kPi * f0 / sr);
      const double a0 = 1.0 + K / Q + K * K;
      hp.b0 = 1.0; hp.b1 = -2.0; hp.b2 = 1.0; hp.a1 = 2.0 * (K * K - 1.0) / a0; hp.a2 = (1.0 - K / Q + K * K) / a0; }
    reset();
}

void LoudnessMeter::reset()
{
    shelf.z1l = shelf.z2l = shelf.z1r = shelf.z2r = 0; hp.z1l = hp.z2l = hp.z1r = hp.z2r = 0;
    inHop = 0; acc = 0; blocks.fill (0); nBlocks = 0; bIdx = 0; momentaryLufs = shortLufs = -120.f;
    hist.fill (0); histEnergySum = 0; histCount = 0;
}

void LoudnessMeter::push (float l, float r)
{
    double xl = run (shelf, l, shelf.z1l, shelf.z2l); xl = run (hp, xl, hp.z1l, hp.z2l);
    double xr = run (shelf, r, shelf.z1r, shelf.z2r); xr = run (hp, xr, hp.z1r, hp.z2r);
    acc += xl * xl + xr * xr;
    if (++inHop < hop) return;
    blocks[(size_t) bIdx] = acc / hop; bIdx = (bIdx + 1) % (int) blocks.size(); nBlocks = std::min (nBlocks + 1, (int) blocks.size());
    inHop = 0; acc = 0;
    auto lufs = [] (double ms) { return ms > 1e-12 ? (float) (-0.691 + 10.0 * std::log10 (ms)) : -120.f; };
    double m4 = 0; const int c4 = std::min (4, nBlocks); for (int k = 1; k <= c4; ++k) m4 += blocks[(size_t) ((bIdx - k + 30) % 30)];
    double s30 = 0; for (int k = 0; k < nBlocks; ++k) s30 += blocks[(size_t) k];
    if (c4 == 4) { momentaryLufs = lufs (m4 / 4); }
    shortLufs = nBlocks >= 30 ? lufs (s30 / 30) : (c4 == 4 ? lufs (s30 / nBlocks) : -120.f);
    if (c4 == 4 && momentaryLufs > -70.f)       // bloc de 400 ms (recouvrement 75 %) au-dessus de la porte absolue
    {
        const int b = std::clamp ((int) ((momentaryLufs + 70.f) * 10.f), 0, kBins - 1);
        hist[(size_t) b]++; histCount++; histEnergySum += m4 / 4;
    }
}

float LoudnessMeter::integrated() const
{
    if (histCount == 0) return -120.f;
    const double ungated = -0.691 + 10.0 * std::log10 (histEnergySum / (double) histCount);
    const double rel = ungated - 10.0;
    double e = 0; uint64_t c = 0;
    for (int b = 0; b < kBins; ++b)
    {
        const double lv = -70.0 + (b + 0.5) / 10.0; if (lv < rel || hist[(size_t) b] == 0) continue;
        e += hist[(size_t) b] * std::pow (10.0, (lv + 0.691) / 10.0); c += hist[(size_t) b];
    }
    return c ? (float) (-0.691 + 10.0 * std::log10 (e / (double) c)) : -120.f;
}

} // namespace rl7
