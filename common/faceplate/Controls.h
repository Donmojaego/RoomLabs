#pragma once
#include <array>
#include <algorithm>
#include <cmath>

namespace rlpanel {
struct Parameter {
    const char* id; const char* name; float low, high, step, initial; const char* unit;
    const char* const* choices=nullptr;
    bool show=true;
};
struct Slot { int parameter; float x, y, radius; };
struct Area { float x=0, y=0, w=0, h=0; };
template <size_t N> struct Preset { const char* name; std::array<float,N> values; };
struct Transport { double bpm=120, ppq=0; bool playing=false, hasPpq=false; };
struct Meter { float left=0, right=0, activity=0; int step=-1; };
inline float gain(float db) noexcept { return std::exp(db*0.11512925465f); }
inline float db(float magnitude) noexcept { return 20*std::log10(std::max(magnitude, 0.00001f)); }
constexpr float pi = 3.14159265359f;
}
