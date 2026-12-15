// Windup Dogs — calibration des presets par la loudness (BS.1770 simplifiée, pondération K) et non par la crête.
// g++ -O2 -std=c++20 -Isource -Itests tools/LoudnessCalib.cpp source/engine/WindupEngine.cpp -o calib && ./calib > presets/levels.json
#include "engine/WindupEngine.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>
struct P { const char* name; int root; float v[19]; };
static const P presets[] = {
#include "factory_presets.inc"
};
#include "params.inc"
static const double SR = 48000;
struct Bq { double b0,b1,b2,a1,a2,z1=0,z2=0; double run(double x){ double y=b0*x+z1; z1=b1*x-a1*y+z2; z2=b2*x-a2*y; return y; } };
// phrase de test : 4 notes puis un accord tenu
static void phrase (wd::Params q, int root, std::vector<float>& L, std::vector<float>& R)
{
    wd::WindupEngine e; e.prepare (SR, 256); e.setParams (q); e.setTransport (120, -1);
    const int n = (int) (6 * SR); L.assign ((size_t) n, 0); R.assign ((size_t) n, 0);
    const bool drum = q.inst == wd::Inst::Drum;
    const int seq[4] = { 0, drum ? 2 : 4, drum ? 9 : 7, drum ? 4 : 12 };
    for (int p = 0, k = 0; p < n; p += 256, ++k)
    {
        const double t = p / SR;
        for (int s = 0; s < 4; ++s) { if (std::abs (t - 0.45 * s) < 128 / SR) e.noteOn (root + seq[s], 0.85f); if (std::abs (t - (0.45 * s + 0.4)) < 128 / SR) e.noteOff (root + seq[s]); }
        if (std::abs (t - 2.0) < 128 / SR) for (int s = 0; s < 3; ++s) e.noteOn (root + seq[s], 0.8f);
        if (std::abs (t - 3.5) < 128 / SR) for (int s = 0; s < 3; ++s) e.noteOff (root + seq[s]);
        e.render (L.data() + p, R.data() + p, std::min (256, n - p));
    }
}
static double lufs (const std::vector<float>& L, const std::vector<float>& R)
{
    double sum = 0; int cnt = 0; const int blk = (int) (0.4 * SR), hop = (int) (0.1 * SR);
    Bq s1[2] = { {1.53512485958697,-2.69169618940638,1.19839281085285,-1.69065929318241,0.73248077421585}, {1.53512485958697,-2.69169618940638,1.19839281085285,-1.69065929318241,0.73248077421585} };
    Bq s2[2] = { {1,-2,1,-1.99004745483398,0.99007225036621}, {1,-2,1,-1.99004745483398,0.99007225036621} };
    std::vector<double> ms (L.size());
    for (size_t i = 0; i < L.size(); ++i) { const double a = s2[0].run (s1[0].run (L[i])), b = s2[1].run (s1[1].run (R[i])); ms[i] = a * a + b * b; }
    std::vector<double> blocks;
    for (int i = 0; i + blk <= (int) ms.size(); i += hop) { double s = 0; for (int k = 0; k < blk; ++k) s += ms[(size_t) (i + k)]; blocks.push_back (s / blk); }
    for (double b : blocks) if (-0.691 + 10 * std::log10 (b + 1e-20) > -70) { sum += b; ++cnt; }
    const double rel = -0.691 + 10 * std::log10 (sum / std::max (1, cnt) + 1e-20) - 10; sum = 0; cnt = 0;
    for (double b : blocks) if (-0.691 + 10 * std::log10 (b + 1e-20) > rel) { sum += b; ++cnt; }
    return -0.691 + 10 * std::log10 (sum / std::max (1, cnt) + 1e-20);
}
int main()
{
    const double target = -17.0, peakCap = -2.0;   // loudness visée ; crête maximale de la phrase
    const int count = (int) (sizeof presets / sizeof presets[0]);
    std::printf ("{\n");
    for (int i = 0; i < count; ++i)
    {
        auto q = toParams (presets[i].v);
        double lvl = q.levelDb;
        for (int it = 0; it < 3; ++it)
        {
            q.levelDb = (float) lvl; std::vector<float> L, R; phrase (q, presets[i].root, L, R);
            double pk = 0; for (size_t k = 0; k < L.size(); ++k) pk = std::max ({ pk, (double) std::abs (L[k]), (double) std::abs (R[k]) });
            const double l = lufs (L, R), pkDb = 20 * std::log10 (pk + 1e-12);
            double d = target - l; d = std::min (d, peakCap - pkDb);
            lvl = std::clamp (lvl + d * 0.95, -30.0, 12.0);
            if (std::abs (d) < 0.2) break;
        }
        std::printf ("  \"%s\": %.1f%s\n", presets[i].name, lvl, i + 1 < count ? "," : "");
    }
    std::printf ("}\n");
}
