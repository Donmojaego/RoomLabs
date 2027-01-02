#pragma once
// X-Ray Crystalizer — moteur sans JUCE.
// Écho granulaire : chaque grain relit un morceau du passé (à l'envers si « Reverse »), transposé,
// puis repart dans la réinjection, filtrée HP/LP et saturée doucement : les répétitions montent ou
// descendent d'un cran à chaque passage (textures scintillantes). Gate et Duck pilotés par l'entrée.
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace xray {

struct Settings {
    float pitch = 12;        // demi-tons, −24 … +24
    float spliceMs = 180;    // taille des grains, 20 … 1000 ms
    float delayMs = 300;     // retard avant la première répétition, 0 … 2000 ms
    float feedback = .45f;   // 0 … 0,95
    bool reverse = true;
    float mix = .35f;        // 0 … 1
    float gateDb = -60;      // −60 = coupé
    float duck = 0;          // 0 … 1
    float hpHz = 120, lpHz = 9000;
    float width = .5f;       // 0 … 1 : décalage des grains entre gauche et droite
    float outputDb = 0;
    bool bypass = false;
};

class OnePole {   // filtre à un pôle, LP ou HP
public:
    void set(float hz, float sr) { a = 1 - std::exp(-2 * 3.14159265f * std::clamp(hz, 10.0f, sr * .45f) / sr); }
    float lp(float x) { z += a * (x - z); z += 1e-25f; z -= 1e-25f; if (std::abs(z) < 1e-20f) z = 0; return z; }
    float hp(float x) { z += a * (x - z); if (std::abs(z) < 1e-20f) z = 0; return x - z; }
    void reset() { z = 0; }
private:
    float a = 1, z = 0;
};

class Engine {
public:
    void prepare(int channelCount, double rate) {
        channels = std::clamp(channelCount, 1, 2);
        sr = static_cast<float>(rate);
        size_t n = 1; while (n < static_cast<size_t>(sr * 4.5f)) n <<= 1;   // 2 s de retard + 1 s × 2 octaves de grain
        mask = n - 1;
        for (auto& b : buf) b.assign(n, 0.0f);
        smooth = 1 - std::exp(-1 / (0.03f * sr));
        envA = 1 - std::exp(-1 / (0.001f * sr)); envR = 1 - std::exp(-1 / (0.08f * sr));
        gateS = 1 - std::exp(-1 / (0.006f * sr));
        reset();
    }
    void reset() {
        for (auto& b : buf) std::fill(b.begin(), b.end(), 0.0f);
        for (auto& c : ch) c = {};
        w = 0; first = true; env = 0; gate = 1;
    }

    void process(float* const* audio, int count, const Settings& target) {
        if (buf[0].empty()) return;
        if (first) { cur = target; cur.mix = target.bypass ? 0 : target.mix; first = false; }
        const float targetMix = target.bypass ? 0.0f : target.mix;
        const float targetOut = target.bypass ? 1.0f : std::pow(10.0f, target.outputDb / 20);
        for (int i = 0; i < count; ++i) {
            // lissage de tous les réglages continus (pas de clic)
            auto sm = [&](float& v, float t) { v += smooth * (t - v); };
            sm(cur.pitch, target.pitch); sm(cur.spliceMs, target.spliceMs); sm(cur.delayMs, target.delayMs);
            sm(cur.feedback, target.feedback); sm(cur.mix, targetMix); sm(cur.duck, target.duck);
            sm(cur.hpHz, target.hpHz); sm(cur.lpHz, target.lpHz); sm(cur.width, target.width); sm(outGain, targetOut);
            sm(revBlend, target.reverse ? 1.0f : 0.0f); sm(cur.gateDb, target.gateDb);
            if ((i & 15) == 0) for (auto& c : ch) { c.hp.set(cur.hpHz, sr); c.lp.set(cur.lpHz, sr); }

            // détection d'entrée (mono)
            float in = 0; for (int c = 0; c < channels; ++c) in = std::max(in, std::abs(audio[c][i]));
            env += (in > env ? envA : envR) * (in - env);
            const float thr = std::pow(10.0f, cur.gateDb / 20);
            const float gateT = cur.gateDb <= -59.5f ? 1.0f : (env > thr ? 1.0f : 0.0f);
            gate += gateS * (gateT - gate);
            const float duckG = 1 - cur.duck * std::min(1.0f, env * 4);

            const float r = std::pow(2.0f, cur.pitch / 12);
            const float L = std::max(16.0f, cur.spliceMs * .001f * sr);
            const float D = cur.delayMs * .001f * sr;
            const float maxSpan = static_cast<float>(mask) - 8;
            for (int c = 0; c < channels; ++c) {
                auto& s = ch[c];
                const float x = audio[c][i];
                buf[c][w] = x + s.fb;
                float wet = 0;
                for (int g = 0; g < 2; ++g) {
                    auto& gr = s.g[g];
                    if (gr.phase >= 1 || !gr.live) {     // nouveau grain : ancré dans le passé
                        gr.phase = gr.live ? gr.phase - 1 : (g * .5f + (c ? cur.width * .25f : 0));
                        gr.live = true; gr.len = L; gr.rate = r;
                        gr.anchor = static_cast<float>(w) - std::min(maxSpan - gr.len * (1 + gr.rate), D) - gr.len * gr.rate;
                    }
                    const float e = gr.phase * gr.len * gr.rate;
                    const float fwd = gr.anchor + e, rev = gr.anchor + gr.len * gr.rate - e;
                    const float win = std::sin(3.14159265f * gr.phase); // Hann : deux grains à 50 % = 1
                    const float v = read(c, fwd) * (1 - revBlend) + read(c, rev) * revBlend;
                    wet += v * win * win;
                    gr.phase += 1 / gr.len;
                }
                wet = s.lp.lp(s.hp.hp(wet));
                s.fb = std::tanh(wet * cur.feedback * 1.1f) / 1.1f; if (std::abs(s.fb) < 1e-20f) s.fb = 0;        // réinjection bornée
                wet *= gate * duckG;
                float y = x * (1 - cur.mix) + wet * cur.mix;
                y *= outGain;
                if (target.bypass && cur.mix < 1e-6f && std::abs(outGain - 1) < 1e-6f) { audio[c][i] = x; s.dcx = s.dcy = 0; continue; }
                { const float d = y - s.dcx + .9995f * s.dcy; s.dcx = y; s.dcy = d; y = d; }   // bloqueur de continu
                { const float m = std::abs(y); if (m > .7f) y = std::copysign(.7f + .19f * std::tanh((m - .7f) / .19f), y); }   // plafond doux < −1 dBFS
                if (std::abs(y) < 1e-20f) y = 0;
                audio[c][i] = y;
            }
            w = (w + 1) & mask;
        }
    }
    float inputLevel() const { return env; }

private:
    float read(int c, float pos) const {
        const float p = pos < 0 ? pos + static_cast<float>(mask + 1) : pos;
        const size_t i0 = static_cast<size_t>(p); const float t = p - static_cast<float>(i0);
        const auto& b = buf[c];
        const float y0 = b[(i0 - 1) & mask], y1 = b[i0 & mask], y2 = b[(i0 + 1) & mask], y3 = b[(i0 + 2) & mask];
        const float c1 = .5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2 * y2 - .5f * y3, c3 = .5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * t + c2) * t + c1) * t + y1;
    }
    struct Grain { float phase = 0, len = 1, rate = 1, anchor = 0; bool live = false; };
    struct Chan { std::array<Grain, 2> g; OnePole hp, lp; float fb = 0, dcx = 0, dcy = 0; };
    int channels = 2; float sr = 48000;
    std::array<std::vector<float>, 2> buf; size_t mask = 0, w = 0;
    std::array<Chan, 2> ch;
    Settings cur; bool first = true;
    float smooth = .001f, outGain = 1, revBlend = 1, env = 0, envA = 1, envR = 1, gate = 1, gateS = 1;
};

struct Preset { const char* name; Settings s; bool sync; int division; };
// division : 0 = 1/16, 1 = 1/8, 2 = 1/8 pointée, 3 = 1/4, 4 = 1/4 pointée, 5 = 1/2, 6 = 1 mesure
inline const std::array<Preset, 12> presets {{
    {"Cristal octave",      {12, 180, 300, .45f, true, .35f, -60, 0, 120, 9000, .5f, 0}, true, 3},
    {"Reverse Shift H3",    {7, 240, 120, .55f, true, .40f, -60, 0, 150, 8000, .6f, 0}, false, 3},
    {"Glace qui craque",    {24, 60, 80, .35f, true, .30f, -60, 0, 600, 14000, .8f, 0}, true, 1},
    {"Sous-sol",            {-12, 300, 400, .50f, true, .35f, -60, 0, 60, 4000, .4f, 0}, true, 5},
    {"Quinte scintillante", {7, 120, 200, .65f, false, .30f, -60, 0, 300, 12000, .7f, 0}, true, 2},
    {"Chœur fantôme",       {-5, 400, 250, .40f, true, .45f, -60, .4f, 200, 7000, 1, 0}, false, 3},
    {"Glitch court",        {12, 30, 60, .25f, true, .35f, -40, 0, 400, 16000, .5f, 0}, true, 0},
    {"Escalier montant",    {5, 200, 300, .80f, false, .35f, -60, .3f, 250, 10000, .5f, 0}, true, 3},
    {"Voix cristalline",    {12, 150, 180, .35f, true, .25f, -60, .6f, 400, 11000, .6f, 0}, true, 1},
    {"Radiographie",        {-24, 500, 500, .45f, true, .30f, -60, 0, 80, 3000, .3f, 0}, true, 6},
    {"Ping des étoiles",    {19, 90, 150, .60f, true, .30f, -50, 0, 900, 18000, .9f, 0}, true, 2},
    {"Doux reflet",         {0, 350, 350, .40f, true, .25f, -60, .5f, 150, 6000, .4f, 0}, false, 3},
}};
} // namespace xray
