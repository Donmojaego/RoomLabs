#include "A7Engine.h"
#include <algorithm>

namespace a7
{
static constexpr double TWO_PI = 6.283185307179586;
static const double kDivBeats[6] = { 8.0, 4.0, 2.0, 1.0, 0.5, 0.25 };   // 2 mesures, 1 mesure, 1/2, 1/4, 1/8, 1/16
static float clean (float x) { return std::isfinite (x) ? x : 0.f; }

double Stage::rateHz (const Bank& b, double bpm)
{
    if (! b.sync) return std::clamp ((double) b.rate, 0.05, 8.0);
    const double t = (std::isfinite (bpm) && bpm >= 20 && bpm <= 999) ? bpm : 120.0;   // repli à 120 BPM
    return t / 60.0 / kDivBeats[std::clamp (b.div, 0, 5)];
}

void Stage::prepare (double s, double base, double exc, bool ch)
{
    sr = s; baseMs = base; maxExc = exc; isChorus = ch;
    len = (int) std::ceil ((base + exc + 2.0) * 0.001 * sr) + 8;
    for (auto& b : buf) b.assign ((size_t) len, 0.f);
    reset();
}

void Stage::reset()
{
    for (auto& b : buf) std::fill (b.begin(), b.end(), 0.f);
    pos = 0; wetEnv = 0; fbState[0] = fbState[1] = 0; hpIn[0] = hpIn[1] = hpOut[0] = hpOut[1] = 0;
}

float Stage::read (int ch, float d) const
{   // interpolation d'Hermite à 4 points
    const float rp = (float) pos - d; float fl = std::floor (rp); const float f = rp - fl;
    int i = (int) fl; auto at = [&] (int k) { k %= len; if (k < 0) k += len; return buf[ch][(size_t) k]; };
    const float y0 = at (i - 1), y1 = at (i), y2 = at (i + 1), y3 = at (i + 2);
    const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
    return ((c3 * f + c2) * f + c1) * f + y1;
}

void Stage::process (float* L, float* R, int nCh, int n, const Bank& b, float engage, double bpm)
{
    const float sm = 1.f - std::exp (-1.f / (0.02f * (float) sr));        // lissage ~20 ms
    const float atk = 1.f - std::exp (-1.f / (0.025f * (float) sr)), rel = 1.f - std::exp (-1.f / (0.1f * (float) sr));
    const float rateT = (float) rateHz (b, bpm);
    const float fbLim = isChorus ? 0.6f : 0.95f;                             // borne de stabilité effective par moteur
    const float fbT = std::clamp (b.feedback, -0.85f, 0.85f) * (fbLim / 0.85f);
    float lastDisp = 0;
    for (int i = 0; i < n; ++i)
    {
        depthSm += (std::clamp (b.depth, 0.f, 1.f) - depthSm) * sm; fbSm += (fbT - fbSm) * sm;
        mixSm += (std::clamp (b.mix, 0.f, 1.f) - mixSm) * sm; engSm += (engage - engSm) * sm; rateSm += (rateT - rateSm) * sm;
        phase += rateSm / sr; if (phase >= 1) phase -= 1;                    // phase continue, même si le tempo change
        const float x[2] = { clean (L[i]), clean (nCh > 1 ? R[i] : L[i]) };
        float wet[2];
        if (isChorus)
        {
            for (int c = 0; c < 2; ++c)
            {   // deux taps par canal, phases décalées ; un tap commun aux deux canaux (L : 0 / 1/3 ; R : 0 / 2/3) pour la compatibilité mono
                const double p1 = phase, p2 = phase + (c == 0 ? 1.0 / 3.0 : 2.0 / 3.0);
                const float e = (float) (maxExc * 0.001 * sr) * depthSm;
                const float d1 = (float) (baseMs * 0.001 * sr) + e * (float) std::sin (TWO_PI * p1), d2 = (float) (baseMs * 0.001 * sr) + e * (float) std::sin (TWO_PI * p2);
                const float t1 = read (c, d1), t2 = read (c, d2), w = 0.5f * (t1 + t2);
                buf[c][(size_t) pos] = x[c] + fbSm * fbState[c]; fbState[c] = w;
                wet[c] = w / (1.f + std::fabs (fbSm));                       // gain stable avec le feedback
                if (c == 0) lastDisp = (d1 / (float) sr * 1000.f) - (float) baseMs;
            }
        }
        else
        {
            for (int c = 0; c < 2; ++c)
            {
                const double p = phase + 0.08 * c;                             // très léger décalage pour la largeur, compatible mono
                const float lfo = 0.5f - 0.5f * (float) std::cos (TWO_PI * p);  // 0..1
                const float dMs = std::max (0.1f, (float) baseMs + (float) maxExc * depthSm * (2.f * lfo - 1.f));
                const float d = dMs * 0.001f * (float) sr;
                const float y = read (c, d);
                const float fbIn = std::tanh (fbSm * y);                        // boucle bornée et douce
                buf[c][(size_t) pos] = x[c] + fbIn;
                wet[c] = y * (1.f - 0.45f * std::fabs (fbSm));                 // compensation de gain avec le feedback
                if (c == 0) lastDisp = dMs - (float) baseMs;
            }
        }
        pos = (pos + 1) % len;
        const float m = mixSm * engSm;
        for (int c = 0; c < 2; ++c) wet[c] = clean (wet[c]);
        const float oL = x[0] + m * (wet[0] - x[0]), oR = x[1] + m * (wet[1] - x[1]);
        L[i] = oL; if (nCh > 1) R[i] = oR;
        const float a = std::fabs (m * 0.5f * (wet[0] + wet[1]));
        wetEnv += (a - wetEnv) * (a > wetEnv ? atk : rel);
    }
    snap.phase.store ((float) phase); snap.disp.store (lastDisp / (float) maxExc); snap.depth.store (depthSm);
    snap.wet.store (wetEnv > 0.00025f ? wetEnv : 0.f);                     // −72 dBFS : en dessous, faisceau éteint
    snap.active.store (mixSm * engSm);
}

void Engine::prepare (double s, int maxBlock)
{
    sr = s; chorus.prepare (s, 11.0, 4.0, true); flanger.prepare (s, 2.1, 1.75, false);
    dryL.assign ((size_t) std::max (1, maxBlock), 0.f); dryR = dryL; cur = next; reset();
}

void Engine::reset()
{
    chorus.reset(); flanger.reset();
    bypSm = cur.bypass ? 1.f : 0.f;
    chEng = cur.mode != Flanger ? 1.f : 0.f; flEng = cur.mode != Chorus ? 1.f : 0.f;
}

void Engine::process (float* L, float* R, int nCh, int n)
{
    cur = next;
    if ((int) dryL.size() < n) { dryL.resize ((size_t) n); dryR.resize ((size_t) n); }   // ne se produit pas si l'hôte respecte maxBlock
    std::copy (L, L + n, dryL.begin()); if (nCh > 1) std::copy (R, R + n, dryR.begin());
    float pin = 0; for (int i = 0; i < n; ++i) pin = std::max (pin, std::fabs (L[i]));
    const float chT = cur.bypass ? 0.f : (cur.mode != Flanger ? 1.f : 0.f), flT = cur.bypass ? 0.f : (cur.mode != Chorus ? 1.f : 0.f);
    chorus.process (L, R, nCh, n, cur.ch, chT, cur.bpm);                   // les deux étages tournent toujours : changements de mode sans clic
    flanger.process (L, R, nCh, n, cur.fl, flT, cur.bpm);
    // protection douce au-dessus de −0,45 dBFS (anti-écrêtage dur) : n'agit qu'en surcharge (feedbacks extrêmes cumulés en DUAL)
    auto soft = [] (float x) { const float t = 0.95f, a = std::fabs (x); return a <= t ? x : std::copysign (t + (0.99f - t) * std::tanh ((a - t) / (0.99f - t)), x); };
    for (int i = 0; i < n; ++i) { L[i] = soft (L[i]); if (nCh > 1) R[i] = soft (R[i]); }
    float pout = 0; for (int i = 0; i < n; ++i) { L[i] = clean (L[i]); pout = std::max (pout, std::fabs (L[i])); if (nCh > 1) R[i] = clean (R[i]); }
    inLevel.store (pin); outLevel.store (pout);
}
} // namespace a7
