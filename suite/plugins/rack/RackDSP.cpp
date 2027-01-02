#include "RackDSP.h"
#include <algorithm>
#include <cmath>

namespace rl::rack
{
void Engine::prepare (double s, int maxBlock)
{
    sr = s;
    for (auto& v : dry) v.assign ((size_t) std::max (1, maxBlock), 0.f);
    for (auto& v : wet) v.assign ((size_t) std::max (1, maxBlock), 0.f);
    for (auto& x : st)
    {
        x.noise.prepare (sr); x.reverb.prepare (sr); x.comp.prepare (sr); x.deess.prepare (sr); x.echo.prepare (sr);
        x.chorus.prepare (sr, false); x.flanger.prepare (sr, true); x.phaser.prepare (sr); x.dist.prepare (sr);
        x.expander.prepare (sr, false); x.gate.prepare (sr, true); x.tune.prepare (sr);
    }
    reset();
}

static void resetModule (auto& x, int m)
{
    const bool all = m < 0;
    if (all || m == Noise) x.noise.reset(); if (all || m == Reverb) x.reverb.reset(); if (all || m == Comp) x.comp.reset();
    if (all || m == DeEss) x.deess.reset(); if (all || m == Echo) x.echo.reset(); if (all || m == Chorus) x.chorus.reset();
    if (all || m == Flanger) x.flanger.reset(); if (all || m == Phaser) x.phaser.reset(); if (all || m == Dist) x.dist.reset();
    if (all || m == Expander) x.expander.reset(); if (all || m == Gate) x.gate.reset(); if (all || m == Tune) x.tune.reset();
}

int Engine::latency() const
{
    int l = 0; for (int k = 0; k < 3; ++k) if (prm.slot[(size_t) k].module == Tune) l += st[(size_t) k].tune.latency();
    return l;
}

void Engine::reset()
{
    for (int k = 0; k < 3; ++k)
    {
        auto& x = st[(size_t) k]; resetModule (x, -1);
        x.active = prm.slot[(size_t) k].module; x.g = 1; x.onS = prm.slot[(size_t) k].on ? 1.f : 0.f;
    }
}

void Engine::runModule (int k, State& s, float* const* io, int numCh, int n)
{
    const Slot& p = prm.slot[(size_t) k];
    switch (s.active)
    {
        case Noise:
        {
            rl::nz::Params q; q.on = p.on; q.type = 1; q.levelDb = -60.f + 60.f * p.a; q.color = p.b * 2 - 1; q.width = p.c; q.keepInput = false;
            s.noise.setParams (q); s.noise.process (io, numCh, n); break;
        }
        case Reverb:
        {
            rl::rv::Params q; q.type = p.a < 0.34f ? 0 : p.a < 0.67f ? 1 : 2; q.size = p.a; q.decay = 0.2f * std::pow (60.f, p.b); q.dampHz = 1500.f * std::pow (12.f, p.c);
            q.mix = 1.f; q.bypass = ! p.on; s.reverb.setParams (q); s.reverb.process (io, numCh, n); break;
        }
        case Comp:     s.comp.process ((float**) io, n, p.a, p.b, p.c); break;
        case DeEss:    s.deess.process ((float**) io, n, p.a, p.b, p.c); break;
        case Echo:     s.echo.process ((float**) io, n, p.a, p.b, p.c, tBpm); break;
        case Chorus:   s.chorus.process ((float**) io, n, p.a, p.b, p.c); break;
        case Flanger:  s.flanger.process ((float**) io, n, p.a, p.b, p.c); break;
        case Phaser:   s.phaser.process ((float**) io, n, p.a, p.b, p.c); break;
        case Dist:     s.dist.process ((float**) io, n, p.a, p.b, p.c); break;
        case Expander: s.expander.process ((float**) io, n, p.a, p.b, p.c); break;
        case Gate:     s.gate.process ((float**) io, n, p.a, p.b, p.c); break;
        case Tune:
        {
            // a = tonalité (Do..Si), b = gamme (chromatique / majeure / mineure), c = vitesse de correction
            tune::Settings t; t.root = std::clamp ((int) std::lround (p.a * 11), 0, 11); t.scale = std::clamp ((int) std::lround (p.b * 2), 0, 2);
            t.retuneMs = 150.f * (1 - p.c) * (1 - p.c); t.amount = 1.f; t.human = 0.25f; t.mix = p.mix * (p.on ? 1.f : 0.f);
            for (int i = 0; i < n; ++i) { auto o = s.tune.tick (io[0][i], io[1][i], t); io[0][i] = o[0]; io[1][i] = o[1]; }
            break;
        }
        default: break;
    }
}

void Engine::process (float* const* io, int numCh, int n)
{
    if (n > (int) dry[0].size()) n = (int) dry[0].size();   // garde-fou (l'hôte respecte maxBlock)
    const float inc = (float) (1.0 / (0.02 * sr));
    for (int k = 0; k < 3; ++k)
    {
        auto& s = st[(size_t) k]; const Slot& p = prm.slot[(size_t) k];
        const int ch = std::min (numCh, 2);
        for (int c = 0; c < 2; ++c) { const float* src = io[std::min (c, ch - 1)]; std::copy (src, src + n, dry[c].begin()); std::copy (src, src + n, wet[c].begin()); }
        float* w[2] = { wet[0].data(), wet[1].data() };   // toujours 2 canaux distincts (mono : copie), les modules traitent en stéréo
        if (s.active != Empty) runModule (k, s, w, 2, n);
        // fondu : g descend vers 0 si le module a changé, puis on bascule et on remonte
        const bool tailOff = s.active == Reverb;   // en OFF la Reverb continue de sonner (queue)
        double acc = 0;
        const float ogT = s.active == Empty ? 1.f : std::pow (10.f, p.outDb / 20.f);
        for (int i = 0; i < n; ++i)
        {
            s.og += 0.002f * (ogT - s.og);                                   // sortie de l'emplacement, lissée (~10 ms)
            const float tgtG = p.module == s.active ? 1.f : 0.f;
            s.g = tgtG > s.g ? std::min (1.f, s.g + inc) : std::max (0.f, s.g - inc);
            s.onS = p.on ? std::min (1.f, s.onS + inc) : std::max (0.f, s.onS - inc);
            const float m = s.active == Empty ? 0.f : p.mix * s.g * (tailOff ? 1.f : s.onS);
            for (int c = 0; c < ch; ++c)
            {
                const float d = dry[c][(size_t) i], e = wet[c][(size_t) i];
                float y;
                if (s.active == Tune) y = e;                                 // retardé en interne : le dosage se fait dans le moteur
                else if (s.active == Reverb) y = d + e * m * 0.9f;               // effet parallèle : le direct reste entier
                else if (s.active == Noise) y = d + e * s.g * s.onS * p.mix;      // le générateur s'ajoute (sa propre sortie = bruit seul)
                else y = d * (1 - m) + e * m;
                io[c][i] = std::isfinite (y) ? y * s.og : d;
            }
            acc += (double) io[0][i] * io[0][i];
        }
        if (s.g <= 0.f && p.module != s.active)
        {
            s.active = p.module; resetModule (s, s.active);
        }
        meter.lvl[(size_t) k].store (n > 0 ? (float) std::sqrt (acc / n) : 0.f);
    }
    const float og = std::pow (10.f, prm.outDb / 20.f);
    double acc = 0;
    for (int c = 0; c < std::min (numCh, 2); ++c) for (int i = 0; i < n; ++i) { io[c][i] = std::clamp (io[c][i] * og, -2.f, 2.f); if (c == 0) acc += (double) io[0][i] * io[0][i]; }
    meter.out.store (n > 0 ? (float) std::sqrt (acc / n) : 0.f);
}
} // namespace rl::rack
