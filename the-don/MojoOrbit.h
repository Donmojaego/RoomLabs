#pragma once
#include <juce_graphics/juce_graphics.h>
#include <algorithm>
#include <array>
#include <cmath>

namespace don {
class MojoOrbit {
public:
    void advance(float drive, float peak, float seconds) {
        const float target = energyFor(peak);
        energy += (target - energy) * (1.f - std::exp(-seconds * (target > energy ? 25.f : 5.f)));
        angle = std::fmod(angle + seconds * rotationSpeed(drive), twoPi);
    }

    void paint(juce::Graphics& g, juce::Rectangle<float> bounds, float drive) const {
        using namespace juce;
        Graphics::ScopedSaveState save(g);
        g.reduceClipRegion(bounds.toNearestInt());

        const auto center = bounds.getCentre();
        const float radius = bounds.getWidth() * .46f;
        const Colour violet {0xffac61ed}, gold {0xffffb966}, blue {0xff8da8ff};
        const auto dial = Rectangle<float>(radius * 2, radius * 2).withCentre(center);
        g.setGradientFill(ColourGradient(Colour(0xff35204d), center, Colour(0x00170d28),
                                         center.translated(radius, 0), true));
        g.fillEllipse(dial);
        g.setColour(violet.withAlpha(.25f + drive * .18f));
        g.drawEllipse(dial, radius * .012f);
        g.setColour(blue.withAlpha(.16f));
        g.drawEllipse(dial.reduced(radius * .087f), radius * .009f);

        for (int mark = 0; mark < 48; ++mark) {
            const float a = float(mark) * twoPi / 48.f;
            const Point<float> ray {std::cos(a), std::sin(a)};
            const bool major = mark % 6 == 0;
            g.setColour(violet.withAlpha(major ? .47f : .21f));
            g.drawLine(Line<float>{center + ray * radius * (major ? .90f : .95f),
                                   center + ray * radius * .985f}, radius * .009f);
        }

        // Project three inclined rings, then draw from the back to the front.
        constexpr int count = 48;
        struct Segment { Point<float> a, b; float z; int ring; };
        std::array<Segment, count * 3> segments;
        struct Node { Point<float> position; float z; int ring; };
        std::array<Node, 6> nodes;
        const float ringRadius = radius * (.86f + energy * .055f);
        for (int ring = 0; ring < 3; ++ring) {
            const float roll = float(ring) * twoPi / 3.f + angle * .42f;
            const float tilt = .99f + .20f * std::sin(angle + float(ring) * 2.0944f);
            const float cx = std::cos(roll), sx = std::sin(roll);
            const float ct = std::cos(tilt), st = std::sin(tilt);
            auto project = [&](float t) -> Node {
                const float x = std::cos(t), y = std::sin(t) * ct, z = std::sin(t) * st;
                const float perspective = 1.f / (1.f - z * .15f);
                return {center + Point<float>{cx * x - sx * y, sx * x + cx * y} * (ringRadius * perspective), z, ring};
            };
            auto previous = project(0.f);
            for (int i = 0; i < count; ++i) {
                const auto next = project(float(i + 1) * twoPi / float(count));
                segments[ring * count + i] = {previous.position, next.position, (previous.z + next.z) * .5f, ring};
                previous = next;
            }
            const float travel = angle * (ring == 1 ? -1.65f : 1.65f) + float(ring) * 1.6f;
            nodes[ring * 2] = project(travel);
            nodes[ring * 2 + 1] = project(travel + twoPi * .5f);
        }

        std::sort(segments.begin(), segments.end(), [](const auto& a, const auto& b) { return a.z < b.z; });
        const std::array<Colour, 3> colours{gold, violet, blue};
        for (const auto& s : segments) {
            const float depth = (s.z + 1.f) * .5f;
            const float light = .28f + .49f * depth + .18f * energy;
            const float width = radius * (.014f + .017f * depth);
            const auto ink = colours[s.ring];
            const Line<float> line(s.a, s.b);
            g.setColour(ink.withAlpha(.11f + .15f * energy));
            g.drawLine(line, width * 3.2f);
            g.setColour(ink.interpolatedWith(Colours::white, depth * .36f).withAlpha(light));
            g.drawLine(line, width);
        }
        std::sort(nodes.begin(), nodes.end(), [](const auto& a, const auto& b) { return a.z < b.z; });
        for (const auto& node : nodes) {
            const auto ink = colours[node.ring];
            const float r = radius * (.034f + .015f * (node.z + 1.f) + .014f * energy);
            const auto point = node.position;
            const auto highlight = point.translated(-r * .34f, -r * .40f);
            g.setColour(ink.withAlpha(.20f + .30f * energy));
            g.fillEllipse(Rectangle<float>(r * 3.3f, r * 3.3f).withCentre(point));
            g.setGradientFill(ColourGradient(Colours::white, highlight, ink.darker(1.05f),
                                             point.translated(r, r), true));
            g.fillEllipse(Rectangle<float>(r * 2.f, r * 2.f).withCentre(point));
        }
    }

    static float rotationSpeed(float drive) { return .32f + 1.22f * drive; }
    static float energyFor(float peak) { return std::clamp(std::sqrt(std::max(0.f, peak)), 0.f, 1.f); }

private:
    static constexpr float twoPi = juce::MathConstants<float>::twoPi;
    float angle = 0.f;
    float energy = 0.f;
};
}
