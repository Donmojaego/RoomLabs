#include "BruceEngine.h"
#include <algorithm>
#include <cmath>

namespace bl
{
namespace { constexpr double PI = 3.14159265358979323846; constexpr double kMaxPeriodS = 2.0, kMaxPreS = 0.5; }

const Div kDivs[] = {
    { "1/64", 0.0625 }, { "1/32T", 1.0 / 12 }, { "1/32", 0.125 }, { "1/16T", 1.0 / 6 }, { "1/16", 0.25 }, { "1/16D", 0.375 },
    { "1/8T", 1.0 / 3 }, { "1/8", 0.5 }, { "1/8D", 0.75 }, { "1/4T", 2.0 / 3 }, { "1/4", 1.0 }, { "1/4D", 1.5 },
    { "1/2T", 4.0 / 3 }, { "1/2", 2.0 }, { "1/2D", 3.0 }, { "1/1", 4.0 }, { "2/1", 8.0 } };
const int kNumDivs = (int) (sizeof (kDivs) / sizeof (kDivs[0]));

void Engine::prepare (double s, int)
{
    sr = s;
    bufLen = (int) (sr * (kMaxPeriodS * kTaps + kMaxPreS)) + 64;
    for (auto& b : buf) b.assign ((size_t) bufLen, 0.f);
    plen = (int) (sr * 0.2) + 8; for (auto& b : pbuf) b.assign ((size_t) plen, 0.f);
    const float cm[4] = { 29.7f, 37.1f, 41.1f, 43.7f }, am[2] = { 5.0f, 1.7f };
    for (int c = 0; c < 2; ++c)
    {
        for (int k = 0; k < 4; ++k) { clen[c][k] = (int) (cm[k] * (1 + 0.023f * c) * sr / 1000); comb[c][k].assign ((size_t) clen[c][k] + 1, 0.f); }
        for (int k = 0; k < 2; ++k) { alen[c][k] = (int) (am[k] * (1 + 0.031f * c) * sr / 1000); apb[c][k].assign ((size_t) alen[c][k] + 1, 0.f); }
    }
    reset();
}

double Engine::periodSamples (int ch) const
{
    const bool right = ch == 1 && ! prm.link && prm.mode == Stereo;
    double ms;
    if (prm.sync) { const int d = std::clamp (right ? prm.divR : prm.div, 0, kNumDivs - 1); ms = 60000.0 / std::clamp (prm.bpm, 20.0, 999.0) * kDivs[d].beats; }
    else ms = right ? prm.timeRMs : prm.timeMs;
    return std::clamp (ms, 1.0, kMaxPeriodS * 1000.0) * sr / 1000.0;
}

void Engine::reset()
{
    for (auto& b : buf) std::fill (b.begin(), b.end(), 0.f);
    for (auto& b : pbuf) std::fill (b.begin(), b.end(), 0.f);
    for (int c = 0; c < 2; ++c) { for (auto& v : comb[c]) std::fill (v.begin(), v.end(), 0.f); for (auto& v : apb[c]) std::fill (v.begin(), v.end(), 0.f);
        for (int k = 0; k < 4; ++k) { cpos[c][k] = 0; cz[c][k] = 0; } for (int k = 0; k < 2; ++k) apos[c][k] = 0; hp[c] = {}; lp[c] = {}; }
    wpos = pw = 0; pph = 0; stutPh = 0; stutG = 1;
    for (int c = 0; c < 2; ++c) { perCur[c] = perNext[c] = perReq[c] = periodSamples (c); perX[c] = 1; perStable[c] = 0; }
    preCur = preNext = preReq = std::round (std::clamp ((double) prm.predelayMs, 0.0, kMaxPreS * 1000) * sr / 1000); preX = 1; preStable = 0;
    fbS[0] = prm.feedback; fbS[1] = prm.link ? prm.feedback : prm.feedbackR; mixS = prm.mix; outS = std::pow (10.f, prm.outputDb / 20.f); byS = prm.bypass ? 1.f : 0.f;
    for (int i = 0; i < kTaps; ++i) { lvlS[(size_t) i] = prm.tapLevel[(size_t) i]; tapsOnS[i] = i < prm.tapsOn ? 1.f : 0.f; }
    eqLoS = prm.eqLowHz; eqHiS = prm.eqHighHz; eqMix = prm.eqOn; pitchMix = prm.pitchOn; verbMix = prm.verbOn; stutMix = prm.stutOn;
}

inline float Engine::readTap (int ch, double d) const
{
    double r = (double) wpos - d; while (r < 0) r += bufLen;
    const int i0 = (int) r; const float f = (float) (r - i0); const int i1 = i0 + 1 >= bufLen ? 0 : i0 + 1;
    const auto& b = buf[ch]; return b[(size_t) i0] + f * (b[(size_t) i1] - b[(size_t) i0]);
}

static void setHP (float f, double sr, float& b0, float& b1, float& b2, float& a1, float& a2)
{ const double w = 2 * PI * f / sr, q = 0.707, al = std::sin (w) / (2 * q), c = std::cos (w), a0 = 1 + al;
  b0 = (float) ((1 + c) / 2 / a0); b1 = (float) (-(1 + c) / a0); b2 = b0; a1 = (float) (-2 * c / a0); a2 = (float) ((1 - al) / a0); }
static void setLP (float f, double sr, float& b0, float& b1, float& b2, float& a1, float& a2)
{ const double w = 2 * PI * f / sr, q = 0.707, al = std::sin (w) / (2 * q), c = std::cos (w), a0 = 1 + al;
  b0 = (float) ((1 - c) / 2 / a0); b1 = (float) ((1 - c) / a0); b2 = b0; a1 = (float) (-2 * c / a0); a2 = (float) ((1 - al) / a0); }

void Engine::process (const float* const* in, int numIn, float* const* out, int numOut, int n)
{
    if (n <= 0 || numOut <= 0 || bufLen == 0) return;
    const float sm = (float) (1 - std::exp (-1.0 / (0.03 * sr))), smSlow = (float) (1 - std::exp (-1.0 / (0.05 * sr)));
    const float fadeInc = (float) (1.0 / (0.06 * sr));
    const int settle = (int) (0.03 * sr);
    // ---- TIME / PRE-DELAY : nouvelle valeur appliquée quand elle est posée (30 ms), par fondu de 60 ms entre deux lectures fixes
    for (int c = 0; c < 2; ++c)
    {
        const double want = periodSamples (c);
        if (std::abs (want - perReq[c]) > 0.5) { perReq[c] = want; perStable[c] = 0; } else perStable[c] += n;
        if (perX[c] >= 1 && std::abs (want - perCur[c]) > 0.5 && perStable[c] >= settle) { perNext[c] = want; perX[c] = 0; }
    }
    { const double want = std::round (std::clamp ((double) prm.predelayMs, 0.0, kMaxPreS * 1000) * sr / 1000);
      if (want != preReq) { preReq = want; preStable = 0; } else preStable += n;
      if (preX >= 1 && want != preCur && preStable >= settle) { preNext = want; preX = 0; } }
    // ---- effets : coefficients une fois par bloc, à partir de fréquences lissées
    eqLoS += (prm.eqLowHz - eqLoS) * std::min (1.f, smSlow * n); eqHiS += (prm.eqHighHz - eqHiS) * std::min (1.f, smSlow * n);
    for (int c = 0; c < 2; ++c) { setHP (std::clamp (eqLoS, 20.f, 4000.f), sr, hp[c].b0, hp[c].b1, hp[c].b2, hp[c].a1, hp[c].a2);
                                  setLP (std::clamp (eqHiS, 500.f, 20000.f), sr, lp[c].b0, lp[c].b1, lp[c].b2, lp[c].a1, lp[c].a2); }
    const double ratio = std::pow (2.0, std::clamp (prm.pitchSemi, -12.f, 12.f) / 12.0), win = 0.06 * sr;
    const double stutPer = 60.0 / std::clamp (prm.bpm, 20.0, 999.0) * kDivs[std::clamp (prm.stutDiv, 0, kNumDivs - 1)].beats * sr;
    const float rampK = (float) (1 - std::exp (-1.0 / (0.003 * sr)));
    const bool monoIn = prm.mode == Mono || prm.mode == PingPong || prm.mode == MonoToStereo || numIn < 2;
    const bool stereoOut = numOut > 1;
    const int K = std::clamp (prm.tapsOn, 1, kTaps);
    // normalisation du niveau wet : l'énergie totale des répétitions ne dépasse jamais celle du son direct
    double E = 0; const float fbT = std::clamp (prm.feedback, 0.f, 0.95f);
    for (int t = 0; t < K; ++t) { const double g = prm.tapLevel[(size_t) t] * std::pow (fbT, t); E += g * g; }
    E /= std::max (0.05, 1.0 - std::pow (fbT, 2 * K)); const float norm = (float) (1.0 / std::sqrt (std::max (1.0, E)));
    float tapPk[kTaps] {}; double aIn = 0, aWet = 0, aOut = 0; float pk = 0;

    for (int i = 0; i < n; ++i)
    {
        // lissages
        fbS[0] += sm * (std::clamp (prm.feedback, 0.f, 0.95f) - fbS[0]);
        fbS[1] += sm * (std::clamp (prm.link ? prm.feedback : prm.feedbackR, 0.f, 0.95f) - fbS[1]);
        mixS += sm * (prm.mix - mixS); outS += sm * (std::pow (10.f, std::clamp (prm.outputDb, -60.f, 12.f) / 20.f) - outS);
        byS += sm * ((prm.bypass ? 1.f : 0.f) - byS);
        for (int t = 0; t < kTaps; ++t) { lvlS[(size_t) t] += sm * (prm.tapLevel[(size_t) t] - lvlS[(size_t) t]); tapsOnS[t] += sm * ((t < K ? 1.f : 0.f) - tapsOnS[t]); }
        eqMix += sm * ((prm.eqOn ? 1.f : 0.f) - eqMix); pitchMix += sm * ((prm.pitchOn ? 1.f : 0.f) - pitchMix);
        verbMix += sm * ((prm.verbOn ? 1.f : 0.f) - verbMix); stutMix += sm * ((prm.stutOn ? 1.f : 0.f) - stutMix);

        const float xl = in[0][i], xr = numIn > 1 ? in[1][i] : xl;
        const float xm = 0.5f * (xl + xr);
        // ---- lectures (avec fondu éventuel entre ancienne et nouvelle période / pré-délai)
        float wFx[2] = { 0, 0 }, wDry[2] = { 0, 0 }, cont[2] = { 0, 0 };
        const int nCh = monoIn ? 1 : 2;
        for (int c = 0; c < nCh; ++c)
        {
            const double pA = perCur[c], pB = perNext[c]; const float xA = perX[c] < 1 ? perX[c] : 1.f;
            const float gB = std::sin (xA * 1.5707963f), gA = perX[c] < 1 ? std::cos (xA * 1.5707963f) : 1.f;
            const float gPB = preX < 1 ? std::sin (preX * 1.5707963f) : 0.f, gPA = preX < 1 ? std::cos (preX * 1.5707963f) : 1.f;
            const float fb = fbS[c]; float fbn = 1;
            for (int t = 0; t < kTaps; ++t, fbn *= fb)
            {
                if (tapsOnS[t] < 1e-4f) continue;
                auto rd = [&] (double per, double pre) { return readTap (c, pre + per * (t + 1)); };
                float v = rd (pA, preCur) * gPA + (preX < 1 ? rd (pA, preNext) * gPB : 0.f);
                if (perX[c] < 1) v = v * gA + (rd (pB, preCur) * gPA + (preX < 1 ? rd (pB, preNext) * gPB : 0.f)) * gB;
                v *= lvlS[(size_t) t] * fbn * tapsOnS[t] * norm;
                if (prm.mode == PingPong || prm.mode == MonoToStereo)
                {   // répartition gauche/droite des répétitions
                    const float pan = prm.mode == PingPong ? (t & 1 ? 1.f : 0.f) : (t & 1 ? 0.78f : 0.22f);
                    const float gl = std::cos (pan * 1.5707963f), gr = std::sin (pan * 1.5707963f);
                    (prm.tapFx[(size_t) t] ? wFx : wDry)[0] += v * gl;
                    (prm.tapFx[(size_t) t] ? wFx : wDry)[1] += v * gr;
                }
                else (prm.tapFx[(size_t) t] ? wFx : wDry)[c] += v;
                tapPk[t] = std::max (tapPk[t], std::abs (v));
            }
            // queue au-delà du dernier carreau : réinjection de la répétition K avec fb^K (stable : fb ≤ 0,95)
            cont[c] = readTap (c, perCur[c] * K) * std::pow (fb, (float) K);
        }
        if (monoIn) { if (prm.mode == Mono || prm.mode == Stereo) { wFx[1] = wFx[0]; wDry[1] = wDry[0]; } }
        // avance des fondus
        for (int c = 0; c < 2; ++c) if (perX[c] < 1) { perX[c] = std::min (1.f, perX[c] + fadeInc); if (perX[c] >= 1) perCur[c] = perNext[c]; }
        if (preX < 1) { preX = std::min (1.f, preX + fadeInc); if (preX >= 1) preCur = preNext; }
        // écriture (avant les effets : les effets ne sont jamais dans la boucle → aucun emballement possible)
        if (monoIn) { buf[0][(size_t) wpos] = buf[1][(size_t) wpos] = xm + cont[0]; }   // droite = gauche : passage en stéréo sans écho fantôme
        else { buf[0][(size_t) wpos] = xl + cont[0]; buf[1][(size_t) wpos] = xr + cont[1]; }
        if (++wpos >= bufLen) wpos = 0;

        // ---- chaîne d'effets sur les carreaux « FX » : EQ → PITCH → STUTTER → REVERB
        float y[2] = { wFx[0], wFx[1] };
        if (eqMix > 1e-4f) for (int c = 0; c < 2; ++c) { const float e = lp[c].run (hp[c].run (y[c])); y[c] += eqMix * (e - y[c]); }
        if (pitchMix > 1e-4f)
        {
            pbuf[0][(size_t) pw] = y[0]; pbuf[1][(size_t) pw] = y[1];
            pph += (1.0 - ratio) / win; pph -= std::floor (pph);
            for (int c = 0; c < 2; ++c)
            {
                float s = 0;
                for (int h = 0; h < 2; ++h)
                {
                    double ph = pph + 0.5 * h; ph -= std::floor (ph);
                    double r = pw - (ph * win + 2); while (r < 0) r += plen;
                    const int i0 = (int) r; const float f = (float) (r - i0); const int i1 = (i0 + 1) % plen;
                    const float w = (float) std::sin (PI * ph); s += (pbuf[c][(size_t) i0] + f * (pbuf[c][(size_t) i1] - pbuf[c][(size_t) i0])) * w * w;
                }
                y[c] += pitchMix * (s - y[c]);
            }
            if (++pw >= plen) pw = 0;
        }
        if (stutMix > 1e-4f || prm.stutOn)
        {
            stutPh += 1.0 / std::max (8.0, stutPer); stutPh -= std::floor (stutPh);
            stutG += rampK * ((stutPh < 0.5 ? 1.f : 0.f) - stutG);
            for (int c = 0; c < 2; ++c) y[c] *= 1 - stutMix * (1 - stutG);
        }
        if (verbMix > 1e-4f)
        {
            const float amt = std::clamp (prm.verbAmt, 0.f, 1.f) * verbMix;
            for (int c = 0; c < 2; ++c)
            {
                float rs = 0;
                for (int k = 0; k < 4; ++k)
                {
                    auto& cb = comb[c][k]; const float o = cb[(size_t) cpos[c][k]];
                    cz[c][k] += 0.35f * (o - cz[c][k]); cb[(size_t) cpos[c][k]] = y[c] + cz[c][k] * 0.8f; if (++cpos[c][k] >= clen[c][k]) cpos[c][k] = 0; rs += o;
                }
                rs *= 0.18f;
                for (int k = 0; k < 2; ++k) { auto& ab = apb[c][k]; const float d = ab[(size_t) apos[c][k]]; const float o = -0.6f * rs + d; ab[(size_t) apos[c][k]] = rs + 0.6f * o; rs = o; if (++apos[c][k] >= alen[c][k]) apos[c][k] = 0; }
                y[c] = y[c] * (1 - 0.35f * amt) + rs * amt;
            }
        }
        // ---- mélange
        const float wet = std::sin (mixS * 1.5707963f) * (1 - byS), dry = std::cos (mixS * 1.5707963f) * (1 - byS) + byS;
        float ol = (xl * dry + (y[0] + wDry[0]) * wet) * outS, orr = (xr * dry + (y[1] + wDry[1]) * wet) * outS;
        if (! std::isfinite (ol) || ! std::isfinite (orr)) { ol = orr = 0; }
        ol = std::clamp (ol, -4.f, 4.f); orr = std::clamp (orr, -4.f, 4.f);
        if (stereoOut) { out[0][i] = ol; out[1][i] = orr; } else out[0][i] = 0.5f * (ol + orr);
        aIn += (double) xm * xm; aWet += 0.5 * ((y[0] + wDry[0]) * (y[0] + wDry[0]) + (y[1] + wDry[1]) * (y[1] + wDry[1])); aOut += 0.5 * (ol * ol + orr * orr);
        pk = std::max (pk, std::max (std::abs (ol), std::abs (orr)));
    }
    for (int t = 0; t < kTaps; ++t) meter.tap[(size_t) t].store (std::max (meter.tap[(size_t) t].load(), tapPk[t]));
    meter.in.store ((float) std::sqrt (aIn / n)); meter.wet.store ((float) std::sqrt (aWet / n)); meter.out.store ((float) std::sqrt (aOut / n));
    meter.outPk.store (std::max (meter.outPk.load(), pk)); meter.periodMs.store ((float) (perCur[0] * 1000 / sr));
}
} // namespace bl
