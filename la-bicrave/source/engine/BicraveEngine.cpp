#include "BicraveEngine.h"
#include <algorithm>

namespace bc
{
static constexpr double PI = 3.14159265358979323846;
static float dbToGain (float db) { return std::pow (10.f, db / 20.f); }
static float polyBlep (double t, double dt)
{
    if (t < dt) { t /= dt; return (float) (t + t - t * t - 1.0); }
    if (t > 1.0 - dt) { t = (t - 1.0) / dt; return (float) (t * t + t + t + 1.0); }
    return 0.f;
}
static float rnd (uint32_t& s) { s = s * 1664525u + 1013904223u; return (float) ((s >> 8) & 0xFFFF) / 32768.f - 1.f; }

// ---------------------------------------------------------------- géométrie du carré → réverbe
static float cross (float ax, float ay, float bx, float by, float cx, float cy) { return (bx - ax) * (cy - ay) - (by - ay) * (cx - ax); }
static bool segX (float ax, float ay, float bx, float by, float cx, float cy, float dx, float dy)
{
    const float d1 = cross (cx, cy, dx, dy, ax, ay), d2 = cross (cx, cy, dx, dy, bx, by), d3 = cross (ax, ay, bx, by, cx, cy), d4 = cross (ax, ay, bx, by, dx, dy);
    return ((d1 > 0) != (d2 > 0)) && ((d3 > 0) != (d4 > 0));
}
bool cornersValid (const float x[4], const float y[4])
{   // arêtes 0-1, 1-2, 2-3, 3-0 : les arêtes opposées ne doivent pas se croiser
    return ! segX (x[0], y[0], x[1], y[1], x[2], y[2], x[3], y[3]) && ! segX (x[1], y[1], x[2], y[2], x[3], y[3], x[0], y[0]);
}
Geometry geometryFromCorners (const float x[4], const float y[4])
{
    float area = 0; for (int i = 0; i < 4; ++i) { const int j = (i + 1) % 4; area += x[i] * y[j] - x[j] * y[i]; }
    area = std::fabs (area) * 0.5f;                                                     // 0..1
    const float w = 0.5f * (std::fabs (x[1] - x[0]) + std::fabs (x[2] - x[3])), h = 0.5f * (std::fabs (y[3] - y[0]) + std::fabs (y[2] - y[1]));
    const float aspect = std::clamp (h / std::max (w, 0.05f), 0.25f, 4.f);              // haut et étroit = long
    const float topW = std::fabs (x[1] - x[0]), botW = std::fabs (x[2] - x[3]), leftH = std::fabs (y[3] - y[0]), rightH = std::fabs (y[2] - y[1]);
    const float asym = std::clamp ((std::fabs (topW - botW) + std::fabs (leftH - rightH)) / std::max (0.1f, w + h), 0.f, 1.f);
    const float cy = 0.25f * (y[0] + y[1] + y[2] + y[3]);                               // 0 haut, 1 bas
    Geometry g;
    g.size = std::clamp (std::sqrt (area), 0.05f, 1.f);
    g.decaySec = std::clamp (0.3f + 2.6f * g.size * std::pow (aspect, 0.6f), 0.3f, 5.f);
    g.diffusion = std::clamp (0.45f + 0.5f * asym, 0.f, 0.95f);
    g.damping = std::clamp (cy, 0.05f, 0.95f);                                          // centre bas = plus sombre
    return g;
}

// ---------------------------------------------------------------- préparation
void Engine::prepare (double sampleRate, int)
{
    sr = sampleRate;
    for (auto& v : voices) v.ks.assign ((size_t) (sr / 20.0) + 4, 0.f);
    stL.assign ((size_t) (sr * 2), 0.f); stR = stL; histL = stL; histR = stL;
    dlL.assign (kMaxDelay, 0.f); dlR = dlL;
    static const int base[kFdn] = { 1031, 1327, 1523, 1789, 2053, 2311, 2609, 2897 };
    for (int i = 0; i < kFdn; ++i) { fdnLen[i] = (int) (base[i] * sr / 44100.0); fdn[i].assign ((size_t) (fdnLen[i] * 3 + 8), 0.f); }
    static const int apb[4] = { 142, 107, 379, 277 };
    for (int i = 0; i < 4; ++i) { apLen[i] = (int) (apb[i] * sr / 44100.0); ap[i].assign ((size_t) apLen[i] + 1, 0.f); }
    cur = next; reset();
}

void Engine::reset()
{
    for (auto& v : voices) { v.active = false; v.env = 0; std::fill (v.ks.begin(), v.ks.end(), 0.f); }
    std::fill (stL.begin(), stL.end(), 0.f); std::fill (stR.begin(), stR.end(), 0.f);
    std::fill (histL.begin(), histL.end(), 0.f); std::fill (histR.begin(), histR.end(), 0.f);
    std::fill (dlL.begin(), dlL.end(), 0.f); std::fill (dlR.begin(), dlR.end(), 0.f);
    for (int i = 0; i < kFdn; ++i) { std::fill (fdn[i].begin(), fdn[i].end(), 0.f); fdnPos[i] = 0; fdnLp[i] = 0; }
    for (int i = 0; i < 4; ++i) { std::fill (ap[i].begin(), ap[i].end(), 0.f); apPos[i] = 0; }
    nHeld = 0; arpNote = -1; arpPhase = 0; arpStep = 0; arpRng = 12345;
    stActive = stCapturing = false; stFade = 0; histPos = 0; dlPos = 0;
    cutSm = cur.cutoff; masterSm = dbToGain (cur.master); levelSm = dbToGain (cur.level);
    mixD = cur.detMix; mixS = cur.semiMix; mixP = cur.pieceMix;
    detOnSm = 0; semiOnSm = cur.semiOn ? 1.f : 0.f; pieceOnSm = cur.pieceOn ? 1.f : 0.f;
    dcXl = dcXr = dcYl = dcYr = 0;
    sizeSm = cur.size; decaySm = cur.decaySec; diffSm = cur.diffusion; dampSm = cur.damping; dlTimeSm = 0;
}

// ---------------------------------------------------------------- notes
void Engine::noteOn (int note, float vel)
{
    if (note < 0 || note > 127) return;
    if (next.arpOn)
    {
        for (int i = 0; i < nHeld; ++i) if (held[i] == note) return;
        if (nHeld < 32) { held[nHeld++] = note; std::sort (held, held + nHeld); }
        if (nHeld == 1) { arpPhase = 1.0; arpStep = 0; }   // première note : le pas démarre tout de suite
        return;
    }
    startVoice (note, vel);
}

void Engine::noteOff (int note)
{
    for (int i = 0; i < nHeld; ++i) if (held[i] == note) { std::copy (held + i + 1, held + nHeld, held + i); --nHeld; break; }
    releaseVoice (note);
}

void Engine::allNotesOff() { nHeld = 0; for (auto& v : voices) if (v.active) v.releasing = true, v.stage = 3; }

void Engine::startVoice (int note, float vel)
{
    Voice* best = nullptr;
    for (auto& v : voices) if (! v.active) { best = &v; break; }
    if (! best)
    {   // vol de voix : la plus ancienne en relâchement, sinon la plus ancienne, avec micro-fondu
        uint32_t oldest = UINT32_MAX;
        for (auto& v : voices) if (v.releasing && v.age < oldest) { oldest = v.age; best = &v; }
        if (! best) for (auto& v : voices) if (v.age < oldest) { oldest = v.age; best = &v; }
    }
    Voice& v = *best;
    const bool stolen = v.active;
    v.active = true; v.releasing = false; v.note = note; v.vel = vel; v.age = ++ageCounter; v.stage = 0;
    if (! stolen) { v.env = 0; v.svIc1 = v.svIc2 = v.svIc1R = v.svIc2R = v.svIc3 = v.svIc4 = v.svIc3R = v.svIc4R = 0; v.brLp = v.brBp = 0; }
    v.rng = 0x9E3779B9u ^ (uint32_t) (note * 2654435761u) ^ ageCounter;
    v.freq = (float) (440.0 * std::pow (2.0, (note - 69 + cur.tune) / 12.0));
    for (int o = 0; o < kOsc; ++o) v.ph[o] = cur.osc[o].phase;
    v.modPh = 0;
    // corde pincée : excitation de bruit filtré dans la ligne de Karplus-Strong
    v.ksLen = std::clamp ((int) (sr / std::max (20.f, v.freq)), 2, (int) v.ks.size() - 1); v.ksPos = 0; v.ksLast = 0;
    float lp = 0;
    for (int i = 0; i < v.ksLen; ++i) { lp += 0.6f * (rnd (v.rng) - lp); v.ks[(size_t) i] = lp * cur.pluck; }
}

void Engine::releaseVoice (int note)
{
    for (auto& v : voices) if (v.active && ! v.releasing && v.note == note) { v.releasing = true; v.stage = 3; }
}

// ---------------------------------------------------------------- rendu d'une voix
float Engine::renderVoice (Voice& v, float& outR)
{
    const float dt1 = 1.f / (float) sr;
    // ADSR (exponentielle, attaque ≥ 1 ms pour éviter les clics)
    const float a = std::max (cur.attack, 0.001f), d = std::max (cur.decay, 0.005f), r = std::max (cur.release, 0.005f);
    switch (v.stage)
    {
        case 0: v.env += dt1 / a * 1.2f; if (v.env >= 1) { v.env = 1; v.stage = 1; } break;
        case 1: v.env += (cur.sustain - v.env) * (1 - std::exp (-dt1 * 6.9f / d)); if (std::fabs (v.env - cur.sustain) < 1e-4f) v.stage = 2; break;
        case 2: v.env = cur.sustain; if (cur.sustain < 1e-3f) { v.active = false; outR = 0; return 0; } break;
        default: v.env *= std::exp (-dt1 * 6.9f / r); if (v.env < 1e-3f) { v.active = false; outR = 0; return 0; }   // −60 dB : la note s'arrête
    }
    float l = 0, rr = 0;
    v.modPh += (float) (0.31 / sr); if (v.modPh >= 1) v.modPh -= 1;
    for (int o = 0; o < kOsc; ++o)
    {
        const auto& op = cur.osc[o];
        if (op.level <= 0.0001f) continue;
        const double drift = 1.0 + 0.0009 * std::sin (2 * PI * (v.modPh * (1.7 + o * 0.37) + o * 0.21));
        const double f = v.freq * drift * std::pow (2.0, op.oct + op.detune / 1200.0), dt = std::min (0.45, f / sr);
        double& ph = v.ph[o]; ph += dt; if (ph >= 1) ph -= 1;
        float s;
        switch (o)
        {
            case 0: s = (float) (2 * ph - 1) - polyBlep (ph, dt); break;                                      // saw
            case 1: s = (float) std::sin (2 * PI * ph); break;                                               // sinus
            case 2: s = (float) (ph < 0.5 ? 4 * ph - 1 : 3 - 4 * ph); break;                                 // triangle
            case 3: { const double pw = 0.5; s = (ph < pw ? 1.f : -1.f) + polyBlep (ph, dt) - polyBlep (std::fmod (ph + 1 - pw, 1.0), dt); break; }   // pulse
            default:  // onde modulée : pulse dont la largeur respire lentement (PWM) + léger repli
            { const double pw = 0.5 + 0.38 * std::sin (2 * PI * v.modPh);
              s = (ph < pw ? 1.f : -1.f) + polyBlep (ph, dt) - polyBlep (std::fmod (ph + 1 - pw, 1.0), dt); s *= 0.8f; }
        }
        s *= op.level;
        const float pg = (op.pan + 1) * 0.25f * (float) PI;
        l += s * std::cos (pg); rr += s * std::sin (pg);
    }
    // couche pincée (Karplus-Strong)
    if (cur.pluck > 0.0001f)
    {
        const float y = v.ks[(size_t) v.ksPos], nxt = v.ks[(size_t) ((v.ksPos + 1) % v.ksLen)];
        const float fb = 0.5f * (y + nxt) * (0.985f + 0.010f * std::min (1.f, cur.decay / 4.f));
        v.ks[(size_t) v.ksPos] = fb; v.ksPos = (v.ksPos + 1) % v.ksLen;
        l += y * 0.9f; rr += y * 0.9f;
    }
    // souffle (bruit filtré autour du fondamental x2) : flûtes, cuivres
    if (cur.breath > 0.0001f)
    {
        const float n = rnd (v.rng), fc = std::min (0.45f, (float) (2 * v.freq / sr));
        const float g = std::tan ((float) PI * fc), k = 1.4f;
        const float hp = (n - (k + g) * v.brBp - v.brLp) / (1 + g * (g + k));
        const float bp = g * hp + v.brBp; v.brBp = g * hp + bp;
        const float lp = g * bp + v.brLp; v.brLp = g * bp + lp;
        l += bp * cur.breath * 0.6f; rr += bp * cur.breath * 0.6f;
    }
    // filtre SVF passe-bas (TPT), coupure modulée par l'enveloppe
    const float fc = std::clamp (cutSm * std::pow (2.f, cur.envAmt * v.env * 3.f), 20.f, std::min (9000.f, (float) (sr * 0.45)));
    const float g = std::tan ((float) PI * fc / (float) sr), k = 2.f - 1.4f * std::clamp (cur.reso, 0.f, 1.f);
    const float a1 = 1 / (1 + g * (g + k)), a2 = g * a1, a3 = g * a2;
    auto svf = [&] (float x, float& ic1, float& ic2) { const float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3; ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2; return v2; };
    l = svf (l, v.svIc1, v.svIc2); rr = svf (rr, v.svIc1R, v.svIc2R);
    l = svf (l, v.svIc3, v.svIc4); rr = svf (rr, v.svIc3R, v.svIc4R);   // 2e étage : 24 dB/oct, moins agressif
    const float amp = v.env * (0.35f + 0.65f * v.vel) * 0.28f;
    outR = rr * amp;
    return l * amp;
}

// ---------------------------------------------------------------- arpégiateur
static const double kArpBeats[6] = { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
void Engine::arpTick (int)
{
    if (nHeld == 0) { if (arpNote >= 0) { releaseVoice (arpNote); arpNote = -1; } return; }
    const double stepSamples = kArpBeats[std::clamp (cur.arpRate, 0, 5)] * 60.0 / std::max (20.0, cur.bpm) * sr;
    const double before = arpPhase;
    arpPhase += 1.0 / stepSamples;
    if (arpPhase >= 0.5 && before < 0.5 && arpNote >= 0) { releaseVoice (arpNote); arpNote = -1; }   // gate 50 %
    if (arpPhase < 1.0) return;
    arpPhase -= 1.0;
    const int octs = std::clamp (cur.arpOct, 1, 3), total = nHeld * octs;
    int idx;
    switch (cur.arpMode)
    {
        case 1: idx = total - 1 - (arpStep % total); break;                                                      // descendant
        case 2: { const int per = std::max (1, 2 * total - 2); const int s = arpStep % per; idx = s < total ? s : per - s; break; }   // aller-retour
        case 3: idx = (int) ((rnd (arpRng) * 0.5f + 0.5f) * total) % total; break;                               // aléatoire (graine fixe)
        default: idx = arpStep % total;
    }
    ++arpStep;
    const int note = held[idx % nHeld] + 12 * (idx / nHeld);
    if (arpNote >= 0) releaseVoice (arpNote);
    arpNote = std::min (127, note); startVoice (arpNote, 0.8f);
}

// ---------------------------------------------------------------- DÉTAIL : stutter (répétitions synchronisées, fondus de 2 ms)
static const double kDivBeats[6] = { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
void Engine::stutter (float& l, float& r)
{
    histL[(size_t) histPos] = l; histR[(size_t) histPos] = r; histPos = (histPos + 1) % (int) histL.size();
    const bool engage = cur.detOn && (cur.detMode == 1 || cur.detHold);
    if (engage && ! stActive)
    {   // capture de la dernière tranche jouée
        stLen = std::clamp ((int) (kDivBeats[std::clamp (cur.detDiv, 0, 5)] * 60.0 / std::max (20.0, cur.bpm) * sr), 64, (int) stL.size() - 1);
        for (int i = 0; i < stLen; ++i) { const int k = (histPos - stLen + i + (int) histL.size()) % (int) histL.size(); stL[(size_t) i] = histL[(size_t) k]; stR[(size_t) i] = histR[(size_t) k]; }
        stActive = true; stRead = 0; stRep = 0;
    }
    if (! engage) stActive = false;
    stFade += ((stActive ? 1.f : 0.f) - stFade) * 0.0015f * (float) (48000.0 / sr) * 8.f;
    if (stFade < 1e-4f && ! stActive) return;
    const int fadeN = std::max (8, (int) (sr * 0.002));
    float w = 1;
    if (stRead < fadeN) w = (float) stRead / fadeN; else if (stRead > stLen - fadeN) w = (float) (stLen - stRead) / fadeN;
    const float sl = stL[(size_t) stRead] * w, srr = stR[(size_t) stRead] * w;
    if (++stRead >= stLen) { stRead = 0; if (cur.detMode == 1 && ++stRep >= 4) stActive = false; }   // verrouillé : nouvelle capture toutes les 4 répétitions
    const float m = stFade * mixD;
    l = l * (1 - m) + sl * m; r = r * (1 - m) + srr * m;
}

// ---------------------------------------------------------------- SEMI : delay (libre ou synchronisé, ping-pong, feedback borné)
static const double kDlyBeats[6] = { 1.0, 0.75, 0.5, 1.0 / 3.0, 0.375, 0.25 };
void Engine::delay (float& l, float& r)
{
    const double target = cur.semiSync ? kDlyBeats[std::clamp (cur.semiDiv, 0, 5)] * 60.0 / std::max (20.0, cur.bpm) * sr : cur.semiMs * 0.001 * sr;
    const float tgt = (float) std::clamp (target, 16.0, (double) kMaxDelay - 4);
    if (dlTimeSm <= 0) dlTimeSm = tgt;
    dlTimeSm += (tgt - dlTimeSm) * 0.0002f;   // glissement de la tête de lecture, jamais de saut
    auto rd = [&] (const std::vector<float>& b) { const float p = (float) dlPos - dlTimeSm + kMaxDelay; const int i = (int) p; const float fr = p - (float) i;
        return b[(size_t) (i % kMaxDelay)] * (1 - fr) + b[(size_t) ((i + 1) % kMaxDelay)] * fr; };
    const float yl = rd (dlL), yr = rd (dlR), fb = std::clamp (cur.semiFb, 0.f, 0.9f);
    if (cur.semiPP) { dlL[(size_t) dlPos] = 0.5f * (l + r) + yr * fb; dlR[(size_t) dlPos] = yl * fb; }
    else { dlL[(size_t) dlPos] = l + yl * fb; dlR[(size_t) dlPos] = r + yr * fb; }
    dlPos = (dlPos + 1) % kMaxDelay;
    const float m = semiOnSm * mixS;
    l += yl * m; r += yr * m;
}

// ---------------------------------------------------------------- PIÈCE : réverbe FDN 8 lignes, géométrie lissée
void Engine::reverb (float& l, float& r)
{
    sizeSm += (cur.size - sizeSm) * 0.0003f; decaySm += (cur.decaySec - decaySm) * 0.0003f;
    diffSm += (cur.diffusion - diffSm) * 0.0003f; dampSm += (cur.damping - dampSm) * 0.0003f;
    float x = 0.5f * (l + r) * 0.35f;
    for (int i = 0; i < 4; ++i)
    {   // diffusion d'entrée
        auto& b = ap[i]; const float y = b[(size_t) apPos[i]], g = 0.35f + 0.4f * diffSm;
        const float v = x + g * y; b[(size_t) apPos[i]] = v; x = y - g * v; apPos[i] = (apPos[i] + 1) % apLen[i];
    }
    float o[kFdn];
    const float lenScale = 0.5f + 1.5f * sizeSm, damp = 0.15f + 0.8f * dampSm;
    for (int i = 0; i < kFdn; ++i)
    {
        const float d = fdnLen[i] * lenScale; const float p = (float) fdnPos[i] - d + (float) fdn[i].size();
        const int k = (int) p; const float fr = p - (float) k; const int n = (int) fdn[i].size();
        o[i] = fdn[i][(size_t) (k % n)] * (1 - fr) + fdn[i][(size_t) ((k + 1) % n)] * fr;
        fdnLp[i] += (o[i] - fdnLp[i]) * (1 - damp * 0.85f); o[i] = fdnLp[i];
    }
    // matrice de Householder
    float sum = 0; for (float v : o) sum += v; sum *= 2.f / kFdn;
    for (int i = 0; i < kFdn; ++i)
    {
        const float d = fdnLen[i] * lenScale / (float) sr;
        const float g = std::pow (10.f, -3.f * d / std::max (0.2f, decaySm));
        fdn[i][(size_t) fdnPos[i]] = (o[i] - sum) * g + x;
        fdnPos[i] = (fdnPos[i] + 1) % (int) fdn[i].size();
    }
    const float wl = (o[0] - o[2] + o[4] - o[6]) * 0.5f, wr = (o[1] - o[3] + o[5] - o[7]) * 0.5f;
    const float m = pieceOnSm * mixP;
    l = l * (1 - 0.5f * m) + wl * m; r = r * (1 - 0.5f * m) + wr * m;
}

// ---------------------------------------------------------------- bloc
void Engine::process (float* L, float* R, int n, double, bool)
{
    const bool wasArp = cur.arpOn;
    cur = next;
    if (wasArp && ! cur.arpOn) { if (arpNote >= 0) releaseVoice (arpNote); arpNote = -1; nHeld = 0; }
    const float c = 1 - std::exp (-1.f / (0.02f * (float) sr));   // lissage ~20 ms
    const float mT = dbToGain (cur.master), lT = dbToGain (cur.level);
    float pk = 0, envMax = 0; int active = 0;
    for (int i = 0; i < n; ++i)
    {
        cutSm += (cur.cutoff - cutSm) * c; masterSm += (mT - masterSm) * c; levelSm += (lT - levelSm) * c;
        mixD += (cur.detMix - mixD) * c; mixS += (cur.semiMix - mixS) * c; mixP += (cur.pieceMix - mixP) * c;
        semiOnSm += ((cur.semiOn ? 1.f : 0.f) - semiOnSm) * c; pieceOnSm += ((cur.pieceOn ? 1.f : 0.f) - pieceOnSm) * c;
        if (cur.arpOn) arpTick (i);
        float l = 0, r = 0;
        for (auto& v : voices) if (v.active) { float vr; l += renderVoice (v, vr); r += vr; }
        // drive léger avec compensation
        if (cur.drive > 0.001f) { const float dg = 1 + 4 * cur.drive, comp = 1 / std::tanh (dg * 0.5f) * 0.5f; l = std::tanh (l * dg) * comp; r = std::tanh (r * dg) * comp; }
        const float g = levelSm; l *= g; r *= g;
        stutter (l, r);
        if (cur.semiOn || semiOnSm > 1e-4f) delay (l, r);
        if (cur.pieceOn || pieceOnSm > 1e-4f) reverb (l, r);
        l *= masterSm; r *= masterSm;
        // coupe-continu à 8 Hz (les ondes asymétriques comme la PWM produisent un peu de DC)
        { const float k = 1 - (float) (2 * PI * 8 / sr); const float yl = l - dcXl + k * dcYl, yr = r - dcXr + k * dcYr; dcXl = l; dcXr = r; dcYl = yl; dcYr = yr; l = yl; r = yr; }
        // protection douce au-dessus de −1 dBFS (n'agit pas aux niveaux normaux)
        auto soft = [] (float x) { const float t = 0.85f; const float a = std::fabs (x); return a <= t ? x : std::copysign (t + (0.891f - t) * std::tanh ((a - t) / (0.891f - t)), x); };
        l = soft (l); r = soft (r);
        L[i] = l; R[i] = r; pk = std::max (pk, std::max (std::fabs (l), std::fabs (r)));
    }
    for (auto& v : voices) if (v.active) { ++active; envMax = std::max (envMax, v.env); }
    meter.level.store (pk); meter.env.store (envMax); meter.notes.store (active);
}
} // namespace bc
