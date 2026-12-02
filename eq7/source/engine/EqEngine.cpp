#include "EqEngine.h"
#include <algorithm>
#include <cmath>
#include <complex>

namespace eq7
{
namespace { constexpr double PI = 3.14159265358979323846; }

void design (Biquad& f, int type, double fs, double freq, double gainDb, double q, int part)
{
    freq = std::clamp (freq, 10.0, fs * 0.49); q = std::clamp (q, 0.05, 40.0);
    const double w = 2 * PI * freq / fs, cw = std::cos (w), sw = std::sin (w), al = sw / (2 * q);
    double A = std::pow (10.0, gainDb / 40), B0, B1, B2, A0, A1, A2;
    int t = type;
    if (type == Tilt) { t = part == 0 ? LowShelf : HighShelf; A = std::pow (10.0, (part == 0 ? -gainDb : gainDb) / 80); }
    else if (part == 1) { f.setIdentity(); return; }
    switch (t)
    {
        case Bell: B0 = 1 + al * A; B1 = -2 * cw; B2 = 1 - al * A; A0 = 1 + al / A; A1 = -2 * cw; A2 = 1 - al / A; break;
        case Notch: B0 = 1; B1 = -2 * cw; B2 = 1; A0 = 1 + al; A1 = -2 * cw; A2 = 1 - al; break;
        case BandPass: B0 = al; B1 = 0; B2 = -al; A0 = 1 + al; A1 = -2 * cw; A2 = 1 - al; break;
        case LowShelf: case HighShelf: default:
        {
            // pente des plateaux réglée par Q (0,707 = classique)
            const double s = 2 * std::sqrt (A) * al;
            if (t == LowShelf) { B0 = A * ((A + 1) - (A - 1) * cw + s); B1 = 2 * A * ((A - 1) - (A + 1) * cw); B2 = A * ((A + 1) - (A - 1) * cw - s); A0 = (A + 1) + (A - 1) * cw + s; A1 = -2 * ((A - 1) + (A + 1) * cw); A2 = (A + 1) + (A - 1) * cw - s; }
            else { B0 = A * ((A + 1) + (A - 1) * cw + s); B1 = -2 * A * ((A - 1) + (A + 1) * cw); B2 = A * ((A + 1) + (A - 1) * cw - s); A0 = (A + 1) - (A - 1) * cw + s; A1 = 2 * ((A - 1) - (A + 1) * cw); A2 = (A + 1) - (A - 1) * cw - s; }
        }
    }
    f.b0 = B0 / A0; f.b1 = B1 / A0; f.b2 = B2 / A0; f.a1 = A1 / A0; f.a2 = A2 / A0;
}

void designCut (std::array<Biquad, 4>& s, int& n, bool high, double fs, double freq, int slope)
{
    const int order = std::clamp (slope / 6, 1, 8);
    freq = std::clamp (freq, 10.0, fs * 0.49);
    const double w = 2 * PI * freq / fs, cw = std::cos (w), sw = std::sin (w);
    n = 0;
    if (order % 2)
    {   // premier ordre (transformée bilinéaire)
        const double K = std::tan (w / 2); auto& f = s[(size_t) n++];
        if (high) { f.b0 = 1 / (1 + K); f.b1 = -f.b0; } else { f.b0 = K / (1 + K); f.b1 = f.b0; }
        f.b2 = 0; f.a1 = (K - 1) / (K + 1); f.a2 = 0;
    }
    for (int k = 0; k < order / 2; ++k)
    {
        const double q = 1.0 / (2 * std::cos ((2 * k + 1 + (order % 2 ? 1 : 0)) * PI / (2 * order) - (order % 2 ? PI / (2 * order) : 0)));
        // Butterworth : pôles à (2k+1)π/2n ; pour l'ordre impair, on saute le pôle réel
        const double qq = order % 2 ? 1.0 / (2 * std::cos ((k + 1) * PI / order)) : 1.0 / (2 * std::cos ((2 * k + 1) * PI / (2 * order)));
        (void) q;
        const double al = sw / (2 * qq); auto& f = s[(size_t) n++];
        const double A0 = 1 + al;
        if (high) { f.b0 = (1 + cw) / 2 / A0; f.b1 = -(1 + cw) / A0; f.b2 = f.b0; }
        else { f.b0 = (1 - cw) / 2 / A0; f.b1 = (1 - cw) / A0; f.b2 = f.b0; }
        f.a1 = -2 * cw / A0; f.a2 = (1 - al) / A0;
    }
}

static double bqMagDb (const Biquad& f, double fs, double hz)
{
    const std::complex<double> z = std::polar (1.0, -2 * PI * hz / fs), z2 = z * z;
    const auto h = (f.b0 + f.b1 * z + f.b2 * z2) / (1.0 + f.a1 * z + f.a2 * z2);
    return 20 * std::log10 (std::max (1e-12, std::abs (h)));
}

double magnitudeDb (const Params& p, double fs, double hz)
{
    double db = 0;
    for (auto& b : p.b)
    {
        if (! b.use || ! b.on) continue;
        Biquad f; design (f, b.type, fs, b.freq, b.gain, b.q, 0); db += bqMagDb (f, fs, hz);
        if (b.type == Tilt) { design (f, b.type, fs, b.freq, b.gain, b.q, 1); db += bqMagDb (f, fs, hz); }
    }
    std::array<Biquad, 4> s; int n = 0;
    if (p.lc.on) { designCut (s, n, true, fs, p.lc.freq, p.lc.slope); for (int i = 0; i < n; ++i) db += bqMagDb (s[(size_t) i], fs, hz); }
    if (p.hc.on) { designCut (s, n, false, fs, p.hc.freq, p.hc.slope); for (int i = 0; i < n; ++i) db += bqMagDb (s[(size_t) i], fs, hz); }
    return db;
}

void Engine::prepare (double s) { fs = s; reset(); }

void Engine::reset()
{
    for (int i = 0; i < kMaxBands; ++i)
    {
        auto& b = st[(size_t) i]; const auto& p = prm.b[(size_t) i];
        b.f[0].reset(); b.f[1].reset(); b.det.reset(); b.sFreq = p.freq; b.sGain = p.gain; b.sQ = p.q; b.env = 0; b.dynDb = 0; b.type = -1;
        b.mix = p.use && p.on ? 1.f : 0.f;
    }
    for (auto& f : lc) f.reset(); for (auto& f : hc) f.reset();
    lcF = prm.lc.freq; hcF = prm.hc.freq; lcSlope = hcSlope = 0; lcMix = prm.lc.on; hcMix = prm.hc.on;
    soloF.reset(); bypassMix = prm.bypass ? 1.f : 0.f; outG = std::pow (10.f, prm.outDb / 20.f); autoG = 1; inMs = outMs = 0; ctr = 0;
    updateCoeffs();
}

void Engine::updateCoeffs()
{
    const float k = 0.25f;   // lissage à chaque mise à jour (toutes les 16 éch. -> ~1,5 ms)
    for (int i = 0; i < kMaxBands; ++i)
    {
        auto& s = st[(size_t) i]; const auto& p = prm.b[(size_t) i];
        if (! p.use && s.mix <= 0) continue;
        s.sFreq = std::exp (std::log (s.sFreq) + k * (std::log (std::max (10.f, p.freq)) - std::log (s.sFreq)));
        s.sGain += k * (p.gain - s.sGain); s.sQ = std::exp (std::log (s.sQ) + k * (std::log (std::max (0.05f, p.q)) - std::log (s.sQ)));
        const double g = s.sGain + (p.dyn ? s.dynDb : 0.f);
        design (s.f[0], p.type, fs, s.sFreq, g, s.sQ, 0); design (s.f[1], p.type, fs, s.sFreq, g, s.sQ, 1);
        if (p.dyn) design (s.det, BandPass, fs, s.sFreq, 0, std::max (0.5f, s.sQ), 0);
        if (s.type != p.type) { if (s.type >= 0) { s.f[0].reset(); s.f[1].reset(); } s.type = p.type; }
    }
    lcF = std::exp (std::log (lcF) + k * (std::log (std::max (10.f, prm.lc.freq)) - std::log (lcF)));
    hcF = std::exp (std::log (hcF) + k * (std::log (std::max (10.f, prm.hc.freq)) - std::log (hcF)));
    if (lcSlope != prm.lc.slope) { for (auto& f : lc) f.reset(); lcSlope = prm.lc.slope; }
    if (hcSlope != prm.hc.slope) { for (auto& f : hc) f.reset(); hcSlope = prm.hc.slope; }
    designCut (lc, nlc, true, fs, lcF, lcSlope); designCut (hc, nhc, false, fs, hcF, hcSlope);
}

void Engine::process (float* L, float* R, int n)
{
    int soloBand = -1; for (int i = 0; i < kMaxBands; ++i) if (prm.b[(size_t) i].use && prm.b[(size_t) i].solo) { soloBand = i; break; }
    if (soloBand >= 0) design (soloF, BandPass, fs, prm.b[(size_t) soloBand].freq, 0, std::max (0.3f, prm.b[(size_t) soloBand].q), 0);
    const float mixInc = 1.f / (0.01f * (float) fs) * 16.f;     // fondus de 10 ms (à la cadence des coefficients)
    const float outTarget = std::pow (10.f, prm.outDb / 20.f);
    const double avg = 1 - std::exp (-1.0 / (1.5 * fs));
    float pkL = 0, pkR = 0; int w = scope.w.load (std::memory_order_relaxed);
    for (int i = 0; i < n; ++i)
    {
        if ((ctr++ & 15) == 0)
        {
            updateCoeffs();
            for (int b = 0; b < kMaxBands; ++b) { auto& s = st[(size_t) b]; const auto& p = prm.b[(size_t) b]; const float t = p.use && p.on ? 1.f : 0.f; s.mix = s.mix < t ? std::min (t, s.mix + mixInc) : std::max (t, s.mix - mixInc); }
            lcMix = std::clamp (lcMix + (prm.lc.on ? mixInc : -mixInc), 0.f, 1.f); hcMix = std::clamp (hcMix + (prm.hc.on ? mixInc : -mixInc), 0.f, 1.f);
            soloMix = std::clamp (soloMix + (soloBand >= 0 ? mixInc : -mixInc), 0.f, 1.f);
            bypassMix = std::clamp (bypassMix + (prm.bypass ? mixInc : -mixInc), 0.f, 1.f);
            outG += 0.2f * (outTarget - outG);
            if (prm.autoGain && inMs > 1e-7 && outMs > 1e-9) { const float want = (float) std::sqrt (inMs / outMs); autoG += 0.002f * (std::clamp (want, 0.25f, 4.f) - autoG); }
            else autoG += 0.01f * (1.f - autoG);
        }
        const float dl = L[i], dr = R[i];
        float l = std::isfinite (dl) ? dl : 0.f, r = std::isfinite (dr) ? dr : 0.f;
        const float il = l, ir = r;
        // Low Cut
        if (lcMix > 0) { float a = l, c = r; for (int k = 0; k < nlc; ++k) { a = lc[(size_t) k].run (0, a); c = lc[(size_t) k].run (1, c); } l += lcMix * (a - l); r += lcMix * (c - r); }
        // bandes
        for (int b = 0; b < kMaxBands; ++b)
        {
            auto& s = st[(size_t) b]; if (s.mix <= 0) continue; const auto& p = prm.b[(size_t) b];
            if (p.dyn)
            {   // détection : signal de la bande (mono) -> enveloppe -> gain dynamique
                const float d = std::abs (s.det.run (0, 0.5f * (l + r)));
                const float at = (float) std::exp (-1.0 / (std::max (0.1f, p.attMs) * 0.001 * fs)), rl = (float) std::exp (-1.0 / (std::max (1.f, p.relMs) * 0.001 * fs));
                s.env = d > s.env ? at * s.env + (1 - at) * d : rl * s.env + (1 - rl) * d;
                const float envDb = 20 * std::log10 (s.env + 1e-9f), over = envDb - p.thr;
                const float tgt = over > 0 ? std::copysign (std::min (std::abs (p.range), over * 0.5f), p.range) : 0.f;
                s.dynDb += 0.01f * (tgt - s.dynDb);
            }
            else s.dynDb = 0;
            float a = l, c = r;
            switch (p.place)
            {
                case Mid: case Side:
                {
                    float m = 0.5f * (l + r), sd = 0.5f * (l - r); float& t = p.place == Mid ? m : sd;
                    t = s.f[0].run (0, t); if (p.type == Tilt) t = s.f[1].run (0, t);
                    a = m + sd; c = m - sd; break;
                }
                case Left: a = s.f[0].run (0, l); if (p.type == Tilt) a = s.f[1].run (0, a); break;
                case Right: c = s.f[0].run (1, r); if (p.type == Tilt) c = s.f[1].run (1, c); break;
                default:
                    a = s.f[0].run (0, l); c = s.f[0].run (1, r);
                    if (p.type == Tilt) { a = s.f[1].run (0, a); c = s.f[1].run (1, c); }
            }
            l += s.mix * (a - l); r += s.mix * (c - r);
        }
        // High Cut
        if (hcMix > 0) { float a = l, c = r; for (int k = 0; k < nhc; ++k) { a = hc[(size_t) k].run (0, a); c = hc[(size_t) k].run (1, c); } l += hcMix * (a - l); r += hcMix * (c - r); }
        // écoute solo (filtre de bande sur l'entrée)
        if (soloMix > 0) { const float a = soloF.run (0, il), c = soloF.run (1, ir); l += soloMix * (a - l); r += soloMix * (c - r); }
        inMs += avg * (0.5 * ((double) il * il + (double) ir * ir) - inMs);
        outMs += avg * (0.5 * ((double) l * l + (double) r * r) - outMs);
        l *= outG * autoG; r *= outG * autoG;
        l += bypassMix * (il - l); r += bypassMix * (ir - r);
        if (! std::isfinite (l) || ! std::isfinite (r)) { l = il; r = ir; reset(); }
        L[i] = l; R[i] = r;
        scope.pre[(size_t) w] = 0.5f * (il + ir); scope.post[(size_t) w] = 0.5f * (l + r); w = (w + 1) & (Scope::N - 1);
        pkL = std::max (pkL, std::abs (l)); pkR = std::max (pkR, std::abs (r));
    }
    scope.w.store (w, std::memory_order_release);
    meter.peakL.store (std::max (pkL, meter.peakL.load() * 0.9f)); meter.peakR.store (std::max (pkR, meter.peakR.load() * 0.9f));
    meter.autoDb.store (20 * std::log10 (autoG));
    for (int b = 0; b < kMaxBands; ++b) meter.dynDb[(size_t) b].store (st[(size_t) b].dynDb);
}
} // namespace eq7
