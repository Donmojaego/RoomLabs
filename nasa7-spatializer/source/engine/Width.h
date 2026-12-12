#pragma once
#include <algorithm>
#include <cmath>
#include <numbers>

namespace nasa {
struct Settings {
    double width = 1, center = 0, focus = 0, mix = 1, output = 0;
    bool bypass = false;
};
struct Feedback {
    double correlation = 1, monoDelta = 0, width = 1, left = 0, right = 0, side = 0;
};
// Focus 0..1 : fréquence sous laquelle les graves restent au centre (0 = coupé, 1 = 400 Hz).
inline double focusHz(double focus) { return focus <= .001 ? 0 : 40 * std::pow(10., focus); }

class Engine {
public:
    void prepare(double rate) {
        *this = {};
        sampleRate = rate;
        slew = 1 - std::exp(-1 / (rate * .02));
        meterSlew = 1 - std::exp(-1 / (rate * .25));
        peakRelease = std::exp(-1 / (rate * .2));
        initialised = false;
    }
    void begin(const Settings& s) {
        target = s;
        if (!initialised) { cur = s; cur.bypass = false; wet = s.bypass ? 0 : 1; initialised = true; }
        lpCoef = focusHz(s.focus) > 0 ? 1 - std::exp(-2 * std::numbers::pi * focusHz(s.focus) / sampleRate) : 0;
    }
    void process(float& left, float& right, bool monoInput) {
        auto step = [this](double& v, double t) { v += (t - v) * slew; };
        step(cur.width, target.width);
        step(cur.center, target.center);
        step(cur.mix, target.mix);
        step(cur.output, target.output);
        step(wet, target.bypass ? 0. : 1.);
        const double l = left, r = monoInput ? left : right;
        double mid = .5 * (l + r), side = .5 * (l - r);
        // Graves recentrés : la partie basse du Side n'est pas élargie.
        double sideLow = 0;
        if (lpCoef > 0) { sideLp += (side - sideLp) * lpCoef; sideLow = sideLp; } else sideLp = 0;
        const double sideHigh = side - sideLow;
        const double widthLow = std::min(cur.width, 1.);
        const double centerGain = std::pow(10., cur.center * 6 / 20);
        double m = mid * centerGain, s = sideLow * widthLow + sideHigh * cur.width;
        // Compensation douce : garde l'énergie à peu près constante quand on élargit.
        const double comp = 1 / std::sqrt(.5 * (centerGain * centerGain + std::max(1., cur.width * cur.width)));
        double pl = (m + s) * comp, pr = (m - s) * comp;
        pl = l + (pl - l) * cur.mix;
        pr = r + (pr - r) * cur.mix;
        const double gain = std::pow(10., cur.output / 20);
        pl *= gain; pr *= gain;
        pl = l + (pl - l) * wet;
        pr = r + (pr - r) * wet;
        if (wet > 1e-6) { pl = ceiling(pl); pr = ceiling(pr); } else { pl = l; pr = r; }
        if (std::abs(pl) < 1e-20) pl = 0;
        if (std::abs(pr) < 1e-20) pr = 0;
        left = static_cast<float>(pl);
        right = static_cast<float>(pr);
        lr += (pl * pr - lr) * meterSlew;
        ll += (pl * pl - ll) * meterSlew;
        rr += (pr * pr - rr) * meterSlew;
        const double ms = .25 * (pl + pr) * (pl + pr), ss = .5 * (pl * pl + pr * pr);
        monoE += (ms - monoE) * meterSlew;
        stE += (ss - stE) * meterSlew;
        const double den = std::sqrt(ll * rr);
        feedback.correlation = den > 1e-9 ? std::clamp(lr / den, -1., 1.) : 1;
        feedback.monoDelta = stE > 1e-10 ? 10 * std::log10(std::max(monoE, 1e-12) / stE) : 0;
        feedback.width = cur.width;
        feedback.left = std::max(std::abs(pl), feedback.left * peakRelease);
        feedback.right = std::max(std::abs(pr), feedback.right * peakRelease);
        feedback.side = stE > 1e-10 ? std::clamp(1 - monoE / stE, 0., 1.) : 0;
    }
    Feedback feedback;
private:
    static double ceiling(double x) {
        constexpr double knee = .7, room = .19;  // crête max ≈ 0.89 (−1 dBFS)
        const double a = std::abs(x);
        return a <= knee ? x : std::copysign(knee + room * std::tanh((a - knee) / room), x);
    }
    Settings target, cur;
    double sampleRate = 48000, slew = .001, meterSlew = .0001, peakRelease = .99, lpCoef = 0;
    double sideLp = 0, wet = 1, lr = 0, ll = 0, rr = 0, monoE = 0, stE = 0;
    bool initialised = false;
};
}
