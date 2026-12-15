#include "Engine.h"
#include <iostream>
#include <limits>

int main() {
    using namespace surgical_eq;
    for (double rate : {44100., 48000., 96000.}) {
        Engine equalizer;
        equalizer.prepare(rate);
        const auto dry = equalizer.tick(.25f, -.25f);
        if (std::abs(dry[0] - .25f) > 1e-6f || std::abs(dry[1] + .25f) > 1e-6f)
            return 1;
        Settings bell;
        bell.gain = 6.0;
        if (std::abs(20.0 * std::log10(response(bell, rate, 1000., 6.0)) - 6.0) > .001)
            return 2;
        Settings highPass;
        highPass.type = Type::highPass;
        highPass.sections = 8;
        if (response(highPass, rate, 500., 0.) > .00002
            || std::abs(response(highPass, rate, 1000., 0.) - std::sqrt(.5)) > .001)
            return 3;
        equalizer.configure(0, highPass);
        bell.dynamic = true;
        equalizer.configure(1, bell);
        for (int i = 0; i < int(rate); ++i) {
            const auto signal = float(std::sin(i * 2. * std::numbers::pi * 1000. / rate));
            const auto output = equalizer.tick(signal, -signal);
            if (!std::isfinite(output[0]) || std::abs(output[0] + output[1]) > 1e-5f)
                return 4;
        }
        if (equalizer.reduction(1) < 3.0 || equalizer.reduction(1) > bell.range)
            return 5;
        const auto clean = equalizer.tick(std::numeric_limits<float>::quiet_NaN(), 0.f);
        if (!std::isfinite(clean[0]) || !std::isfinite(clean[1]))
            return 6;
        std::cout << rate << " Hz: flat, bell gain, 96 dB/oct cutoff and linked dynamics passed\n";
    }
}
