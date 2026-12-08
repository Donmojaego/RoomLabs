#include "ReverbDSP.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace rl::rv
{
namespace { constexpr double PI = 3.14159265358979323846; }

// longueurs de base (ms, nombres « premiers entre eux » une fois en échantillons) par type
static const float kBase[4][8] = {
    { 11.3f, 13.7f, 16.1f, 18.9f, 21.4f, 24.2f, 27.3f, 30.1f },      // Room : petit, dense
    { 29.7f, 37.1f, 41.9f, 47.3f, 53.9f, 61.1f, 67.7f, 73.9f },      // Hall : grand, lent
    { 7.9f, 11.1f, 14.3f, 17.7f, 20.9f, 24.1f, 27.7f, 31.3f },       // Plate : très diffus, brillant
    { 17.9f, 21.3f, 25.1f, 28.7f, 33.1f, 37.3f, 41.9f, 46.1f },      // Chamber : chambre d'écho, moyenne, très diffuse
};
static const float kAp[4][4] = { { 4.1f, 3.3f, 2.3f, 1.7f }, { 6.7f, 5.1f, 3.7f, 2.9f }, { 3.1f, 2.6f, 1.9f, 1.3f }, { 5.3f, 4.3f, 3.1f, 2.3f } };

void Tank::prepare (double s)
{
    sr = s; maxLen = (int) (sr * 0.16) + 8;
    for (auto& l : line) l.assign ((size_t) maxLen, 0.f);
    for (auto& a : ap) a.assign ((size_t) (sr * 0.02) + 4, 0.f);
    erBuf.assign ((size_t) (sr * 0.1) + 4, 0.f);
    configure (1, 0.6f, s);
}

void Tank::configure (int type, float size, double s)
{
    sr = s; type = std::clamp (type, 0, 3);
    const float k = 0.45f + 1.1f * std::clamp (size, 0.f, 1.f);
    auto prime = [] (int n) { auto isP = [] (int x) { if (x < 2) return false; for (int d = 2; d * d <= x; ++d) if (x % d == 0) return false; return true; }; while (! isP (n)) ++n; return n; };
    for (int i = 0; i < N; ++i) { len[i] = std::clamp (prime ((int) (kBase[type][i] * k * sr / 1000.0)), 16, maxLen - 4); pos[i] %= len[i]; }
    for (int i = 0; i < AP; ++i) { apLen[i] = std::clamp (prime ((int) (kAp[type][i] * sr / 1000.0)), 8, (int) ap[i].size() - 2); apPos[i] %= apLen[i]; }
    apGain = type == 2 ? 0.72f : type == 3 ? 0.68f : 0.6f;
    // premières réflexions : plus discrètes qu'avant et jamais sous 7 ms (un écho à 4 ms mélangé au son direct
    // creusait un filtre en peigne audible comme un « flanger »)
    erAmt = type == 0 ? 0.20f : type == 1 ? 0.13f : type == 3 ? 0.16f : 0.f;
    const float erMs[ER] = { 7.3f, 9.7f, 13.1f, 17.9f, 22.3f, 28.7f, 34.1f, 41.3f };
    for (int i = 0; i < ER; ++i) { erTap[i] = std::min ((int) erBuf.size() - 2, (int) (erMs[i] * k * sr / 1000.0)); erGain[i] = (i & 1 ? -1.f : 1.f) * std::pow (0.82f, (float) i); }
}

void Tank::clear()
{
    for (auto& l : line) std::fill (l.begin(), l.end(), 0.f);
    for (auto& a : ap) std::fill (a.begin(), a.end(), 0.f);
    std::fill (erBuf.begin(), erBuf.end(), 0.f); std::fill (std::begin (lp), std::end (lp), 0.f);
}

void Tank::setDecay (float decay)
{
    // gains de boucle calculés une fois par bloc (et plus 8 « pow » par échantillon) + normalisation d'énergie :
    // une queue longue n'est plus plus forte qu'une queue courte (cause principale de saturation des longs DECAY)
    double e = 0;
    for (int i = 0; i < N; ++i) { gain[i] = (float) std::pow (10.0, -3.0 * len[i] / (decay * sr)); e += gain[i] * gain[i]; }
    norm = (float) std::sqrt (std::max (0.02, 1.0 - e / N));
}

void Tank::process (float inL, float inR, float& outL, float& outR, float, float dampA, float width)
{
    // diffusion d'entrée (mono) : 4 passe-tout en série
    float x = 0.5f * (inL + inR);
    for (int i = 0; i < AP; ++i)
    {
        auto& b = ap[i]; const float d = b[(size_t) apPos[i]];
        const float y = -apGain * x + d; b[(size_t) apPos[i]] = x + apGain * y; x = y;
        if (++apPos[i] >= apLen[i]) apPos[i] = 0;
    }
    // premières réflexions
    erBuf[(size_t) erPos] = 0.5f * (inL + inR);
    float erL = 0, erR = 0; const int es = (int) erBuf.size();
    for (int i = 0; i < ER; ++i) { int r = erPos - erTap[i]; if (r < 0) r += es; (i & 1 ? erR : erL) += erBuf[(size_t) r] * std::abs (erGain[i]); }
    if (++erPos >= es) erPos = 0;
    // FDN : sorties, mélange de Householder, amortissement, réinjection
    modPh += 0.7 / sr; if (modPh >= 1) modPh -= 1;
    float o[N], sum = 0;
    for (int i = 0; i < N; ++i)
    {
        // légère modulation de 2 lignes (évite le son métallique), lecture interpolée
        float rd = (float) pos[i];
        if (i < 2) rd -= 1.5f + 1.5f * (float) std::sin (2 * PI * (modPh + 0.5 * i));
        int r0 = (int) std::floor (rd); const float fr = rd - (float) r0; r0 %= len[i]; if (r0 < 0) r0 += len[i];
        const int r1 = (r0 + 1) % len[i];
        o[i] = line[i][(size_t) r0] * (1 - fr) + line[i][(size_t) r1] * fr;
        sum += o[i];
    }
    sum *= 2.f / N;
    for (int i = 0; i < N; ++i)
    {
        float y = (o[i] - sum) * gain[i];
        lp[i] += dampA * (y - lp[i]); y = lp[i];
        line[i][(size_t) pos[i]] = y + x * (i & 1 ? -0.5f : 0.5f);
        if (++pos[i] >= len[i]) pos[i] = 0;
    }
    const float a = o[0] + o[2] + o[4] + o[6], b = o[1] + o[3] + o[5] + o[7];
    const float m = 0.5f * (a + b), sd = 0.5f * (a - b) * width * 0.8f;   // 0.8 : garde la compatibilité mono (perte ≤ 4 dB à 100 %)
    const float erM = 0.5f * (erL + erR), erS = 0.5f * (erL - erR) * std::min (1.f, width);
    outL = (m + sd) * 0.62f * norm + (erM + erS) * erAmt; outR = (m - sd) * 0.62f * norm + (erM - erS) * erAmt;
}

void Engine::prepare (double s)
{
    sr = s; smK = (float) (1 - std::exp (-1.0 / (0.02 * sr)));
    tank[0].prepare (sr); tank[1].prepare (sr);
    pre.assign ((size_t) (sr * 0.26) * 2 + 4, 0.f);
    reset();
}

void Engine::reset()
{
    tank[0].clear(); tank[1].clear(); std::fill (pre.begin(), pre.end(), 0.f); prePos = 0;
    curType = prm.type; curSize = prm.size; lastSizeReq = prm.size; sizeStable = 0;
    tank[active].configure (curType, curSize, sr); recycling = false;
    tIn[active] = 1; tOut[active] = 1; tIn[1 - active] = 0; tOut[1 - active] = 0; tEnv[0] = tEnv[1] = 0;
    decayS = prm.decay; dampS = prm.dampHz; mixS = prm.mix; widthS = prm.width; lowS = prm.lowCutHz;
    inGate = prm.bypass ? 0.f : 1.f; byS = prm.bypass ? 1.f : 0.f;
    inGS = std::pow (10.f, prm.inputDb / 20.f); outGS = std::pow (10.f, prm.outputDb / 20.f);
    pdCur = pdNext = pdReq = (int) std::lround (std::clamp (prm.predelayMs, 0.f, 250.f) * 0.001 * sr); pdX = 1; pdFading = false; pdStable = 0;
    hpZL = hpZR = hpXL = hpXR = 0;
}

void Engine::process (float* const* io, int numCh, int n)
{
    if (numCh <= 0 || n <= 0 || pre.empty()) return;
    // ---- TYPE / SIZE : nouvelles longueurs de lignes → fondu enchaîné entre deux moteurs (120 ms).
    // Correctif « flanging » : avant, chaque micro-mouvement de SIZE relançait un fondu entre deux réseaux aux
    // longueurs presque identiques (peigne mouvant). On attend maintenant que SIZE soit stable 60 ms.
    if (std::abs (prm.size - lastSizeReq) > 1e-4f) { lastSizeReq = prm.size; sizeStable = 0; } else sizeStable += n;
    const bool typeChanged = prm.type != curType, sizeChanged = std::abs (prm.size - curSize) > 0.01f && sizeStable >= (int) (0.06 * sr);
    if (typeChanged || sizeChanged)
    {
        const int other = 1 - active;
        if (tEnv[other] < 1e-9f || tOut[other] < 1e-4f)
        {   // l'autre moteur est libre : il devient le moteur actif ; l'ancien ne reçoit plus rien et sa queue s'éteint
            tank[other].clear(); tank[other].configure (prm.type, prm.size, sr); tOut[other] = 1; tEnv[other] = 0;
            active = other; curType = prm.type; curSize = prm.size; recycling = false;
        }
        else recycling = true;    // l'ancien sonne encore : on le baisse en 80 ms avant de le réutiliser
    }
    // ---- PRE-DELAY : cible arrondie à l'échantillon ; si elle change, fondu 40 ms entre deux lectures fixes
    const int ps = (int) pre.size() / 2;
    const int pdTarget = (int) std::lround (std::clamp (prm.predelayMs, 0.f, 250.f) * 0.001 * sr);
    // on attend que le réglage soit posé (60 ms sans bouger) : un seul fondu par geste, jamais une rafale de fondus
    if (pdTarget != pdReq) { pdReq = pdTarget; pdStable = 0; } else pdStable += n;
    if (! pdFading && pdTarget != pdCur && pdStable >= (int) (0.06 * sr)) { pdNext = std::clamp (pdTarget, 0, ps - 2); pdX = 0; pdFading = true; }
    const float pdInc = (float) (1.0 / (0.08 * sr));
    const float kIn = (float) (1 - std::exp (-1.0 / (0.025 * sr))), kOut = (float) (1 - std::exp (-1.0 / (0.025 * sr))), kEnv = (float) (1 - std::exp (-1.0 / (0.05 * sr)));
    const float dec = std::clamp (prm.decay, 0.1f, 30.f);
    decayS = dec; tank[0].setDecay (dec); tank[1].setDecay (dec);
    const float inGT = std::pow (10.f, std::clamp (prm.inputDb, -60.f, 24.f) / 20.f), outGT = std::pow (10.f, std::clamp (prm.outputDb, -60.f, 24.f) / 20.f);
    double aIn = 0, aInR = 0, aWet = 0, aWetR = 0, aOut = 0, aOutR = 0; float pIn = 0, pOut = 0, pWet = 0;
    for (int i = 0; i < n; ++i)
    {
        dampS += smK * (prm.dampHz - dampS); mixS += smK * (prm.mix - mixS);
        widthS += smK * (prm.width - widthS); lowS += smK * (prm.lowCutHz - lowS);
        inGate += smK * ((prm.bypass ? 0.f : 1.f) - inGate); byS += smK * ((prm.bypass ? 1.f : 0.f) - byS);
        inGS += smK * (inGT - inGS); outGS += smK * (outGT - outGS);
        const float dl = io[0][i] * inGS, dr = (numCh > 1 ? io[1][i] : io[0][i]) * inGS;
        pre[(size_t) (2 * prePos)] = dl * inGate; pre[(size_t) (2 * prePos + 1)] = dr * inGate;
        auto rd = [&] (int d, int ch) { int r = prePos - d; if (r < 0) r += ps; return pre[(size_t) (2 * r + ch)]; };
        float il = rd (pdCur, 0), ir = rd (pdCur, 1);
        if (pdFading)
        {
            pdX = std::min (1.f, pdX + pdInc); const float g1 = std::sin (pdX * 1.5707963f), g0 = std::cos (pdX * 1.5707963f);
            il = il * g0 + rd (pdNext, 0) * g1; ir = ir * g0 + rd (pdNext, 1) * g1;
            if (pdX >= 1) { pdCur = pdNext; pdFading = false; }
        }
        if (++prePos >= ps) prePos = 0;
        const float dampA = (float) (1 - std::exp (-2 * PI * std::clamp (dampS, 500.f, 20000.f) / sr));
        float wl = 0, wr = 0;
        for (int t = 0; t < 2; ++t)
        {
            const bool isAct = t == active;
            tIn[t] += kIn * ((isAct ? 1.f : 0.f) - tIn[t]);
            tOut[t] += kOut * ((isAct || ! recycling ? 1.f : 0.f) - tOut[t]);
            if (! isAct && tEnv[t] < 1e-9f && tIn[t] < 1e-4f) continue;     // moteur éteint : rien à calculer
            float a, b; tank[t].process (il * tIn[t], ir * tIn[t], a, b, dec, dampA, widthS);
            tEnv[t] += kEnv * (a * a + b * b - tEnv[t]);
            wl += a * tOut[t]; wr += b * tOut[t];
        }
        const float hpA = (float) std::exp (-2 * PI * lowS / sr);
        const float yl = hpA * (hpZL + wl - hpXL); hpXL = wl; hpZL = yl;
        const float yr = hpA * (hpZR + wr - hpXR); hpXR = wr; hpZR = yr;
        // mélange à puissance constante ; en bypass le direct remonte progressivement (plus de saut de niveau)
        const float dry = std::cos (mixS * 1.5707963f) * (1 - byS) + byS, wet = std::sin (mixS * 1.5707963f);
        float ol = (dl * dry + yl * wet) * outGS, orr = (dr * dry + yr * wet) * outGS;
        if (! std::isfinite (ol) || ! std::isfinite (orr)) { ol = orr = 0; tank[0].clear(); tank[1].clear(); hpZL = hpZR = hpXL = hpXR = 0; }
        // plus de saturation « tanh » cachée (elle colorait le son dès -1 dBFS) : seule une butée à ±4 (+12 dBFS)
        // empêche un hôte de recevoir des valeurs absurdes ; en usage normal elle n'est jamais atteinte
        ol = std::clamp (ol, -4.f, 4.f); orr = std::clamp (orr, -4.f, 4.f);
        io[0][i] = ol; if (numCh > 1) io[1][i] = orr;
        aIn += (double) dl * dl; aInR += (double) dr * dr; aWet += (double) yl * yl; aWetR += (double) yr * yr; aOut += (double) ol * ol; aOutR += (double) orr * orr;
        pIn = std::max (pIn, std::max (std::abs (dl), std::abs (dr))); pOut = std::max (pOut, std::max (std::abs (ol), std::abs (orr)));
        pWet = std::max (pWet, std::max (std::abs (yl), std::abs (yr)) * wet);
    }
    auto r = [n] (double a) { return (float) std::sqrt (a / n); };
    meter.inL.store (r (aIn)); meter.inR.store (r (aInR)); meter.wetL.store (r (aWet) * std::sin (mixS * 1.5707963f)); meter.wetR.store (r (aWetR) * std::sin (mixS * 1.5707963f));
    meter.outL.store (r (aOut)); meter.outR.store (r (aOutR)); // crêtes « depuis la dernière lecture » : l'interface les relève (exchange) sans perdre un transitoire court
    meter.inPk.store (std::max (meter.inPk.load(), pIn)); meter.outPk.store (std::max (meter.outPk.load(), pOut)); meter.wetPk.store (std::max (meter.wetPk.load(), pWet));
    accIn += (float) aIn; accWet += (float) aWet; accN += n;
    if (accN >= (int) (sr / 30)) { meter.decayEnv[(size_t) envPos].store (std::sqrt (accWet / accN)); envPos = (envPos + 1) % 48; accIn = accWet = 0; accN = 0; }
}
} // namespace rl::rv
