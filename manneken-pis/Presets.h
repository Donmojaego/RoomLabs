#pragma once
#include <array>

namespace mps {

enum Category { CatSynths = 0, CatPads = 1, CatLeads = 2, CatArps = 3, NumCategories = 4 };
constexpr std::array<const char*, NumCategories> kCategoryNames {
    "Synths", "Pads", "Leads", "Arpeggiators"
};

struct PresetSpec {
    const char* name;
    int category;       // 0 Synths, 1 Pads, 2 Leads, 3 Arpeggiators
    int oscA, oscB;     // 0 Sine, 1 Saw, 2 Pulse, 3 Tri, 4 Wavetable
    float fm, cut, mix, fx, motion, level;
    float spread, attack, decay, sustain, release, sub;
    int cutMode, sync;  // 0..2
    float resonance, body, chorus, delay, morph, noise, glide, modFilter, modPitch;
    int arpMode;        // -1 off, 0 Up, 1 Down, 2 UpDown, 3 OctUp, 4 Fifth, 5 Bounce
    int arpRateDiv;     // 0:1/8, 1:1/16, 2:1/8T, 3:1/4
};

constexpr int kPresetsPerCategory = 60;
constexpr int kPresetCount = NumCategories * kPresetsPerCategory; // 240 presets (4 x 60 >= 180)

namespace detail {
constexpr std::array<const char*, 60> kSynthNames {
    "Brussels Flow", "Grand Place Brass", "Bronze Sub", "Velvet Saw", "Rue Neuve Pulse",
    "Marolles Funk", "Sablon Poly", "Atomium Chrome", "Toone Strings", "Canal Horizon",
    "Gilded Valve", "Gaufre Warmth", "Chocolat Cream", "Blue Conduit", "Cinquantenaire",
    "Sainte-Catherine", "Louvain Acid", "Praline Pluck", "Carillon Synth", "Bourse Saw",
    "Midi Night", "Etterbeek Mono", "Uccle Velvet", "Schuman Drive", "Noir Jaune Rouge",
    "Beguinage PadSynth", "Ixelles Crunch", "Halles St Germain", "Koekelberg Bass", "Flagey Comp",
    "Docks Electrique", "Tour & Taxis", "TervurenKeys", "Senne Sub Bass", "Meuse Pluck",
    "Galerie Royale", "Coudenberg Poly", "Laken Mirage", "Anderlecht Grip", "Molenbeek Pulse",
    "Jette Analog", "Woluwe Silk", "Watermael Drift", "Auderghem Wire", "Berchem Punch",
    "Ganshoren Bell", "Evere Wave", "Forest Deep", "Neder-Over Groove", "Zaventem Jet",
    "Speculoos Crunch", "Kriek Spark", "Gueuze Fizzy", "Orval Warmth", "Chimay Organ",
    "Bruegel Layer", "Magritte Cloud", "Horta Curves", "Ensor Color", "Brel Brass"
};
constexpr std::array<const char*, 60> kPadNames {
    "Porcelain Flux", "Brussels Mist", "Nordic Dawn", "De Brouckere Veil", "Iris Horizon",
    "Liquid Stone", "Basalt Choir", "Glass Tube Echo", "Rain over Senne", "Fountain Drift",
    "Velvet Canopy", "Copper Nimbus", "Celestial Dome", "Frost Conduit", "Delft Dream",
    "Cobblestone Haze", "Amber Cathedral", "Royal Conservatory", "Twilight Tram", "Silk Pavilion",
    "Azure Lagoon", "Nordic Breath", "Cloud Architecture", "Porcelain Tide", "Golden Fleece",
    "Nocturne Belge", "Winter Garden", "Serre Royale", "Breeze of Bruges", "Ghent Bell Halo",
    "Ostende Fog", "Dune Shimmer", "Scheldt Mirror", "Ardennes Canopy", "Fagne Moss",
    "Meuse Reflection", "Spa Thermal", "Namur Citadel", "Dinant Cliff", "Durbuy Mist",
    "Han Cavern", "Orval Abbey", "Stavelot Choir", "Tournai Spire", "Mons Belfry",
    "Ypres Moonrise", "Kortrijk Linen", "Hasselt Gin Bloom", "Leuven Library", "Mechelen Chimes",
    "Antwerp Harbour", "Diamond Refraction", "Schelde Sunset", "Canal Lantern", "Place Poelaert",
    "Bois de la Cambre", "Soignes Cathedral", "Cinquante Bloom", "Etoile Astrale", "Iris Eternal"
};
constexpr std::array<const char*, 60> kLeadNames {
    "Manneken Solo", "Zinc Flute", "Fountain Jet", "Golden Valve", "Copper Horn",
    "Delft Clarinet", "Electric Lace", "Brussels Whistler", "Brass Courier", "Velvet Razor",
    "Acid Tram", "Atomium Beam", "Pure Sine Glide", "Crystal Bow", "Saffron Reed",
    "Neon Bistro", "Waffle Drive", "Satin Flute", "Subway Siren", "Vortex Solo",
    "Flemish Violin", "Trumpet Major", "Square Hero", "Sawtooth Duel", "FM Canary",
    "Glass Oboe", "Pavement Funk", "Jazz Cellar", "Klara Theme", "Ancienne Belgique",
    "Botanique Lead", "Flagey Soloist", "Bozar Whisper", "Atom Glow", "Metro Line 1",
    "Boulevard Anspach", "Grand Sablon", "Jeu de Balle", "Matonge Groove", "Porte de Namur",
    "Avenue Louise", "Chaussee Glide", "Place Jourdan", "Parc Royale", "Cinquantenaire Solo",
    "Triumph Brass", "Pipe Pressure", "Pressure Jet", "Hydra Synth", "Steam Flute",
    "Porcelain Voice", "Ivory Lead", "Cobalt Edge", "Cyan Laser", "Belfort Clarion",
    "Comic Ink Lead", "Tintin Rocket", "Spirou Bounce", "Schtroumpf Whistle", "Brussels Encore"
};
constexpr std::array<const char*, 60> kArpNames {
    "Fountain Cascade", "Brussels Clockwork", "Delft Sequencer", "Water Drops", "Glass Gears",
    "Atomium Orbit", "Tramway Rhythm", "Bell Arpeggio", "Royal Step", "Cobble Runner",
    "Canal Ripple", "Arcade Cascade", "Flux Pulse", "Crystal Stairs", "Steel Pendulum",
    "Valve Sequencer", "Golden Droplets", "Porcelain Chimes", "Copper Spiral", "Electro Brussels",
    "Eurostar Arp", "Metro Pulse", "MIDI Conduit", "Fountain Engine", "Bruges Lace",
    "Carillon 16th", "Harmonic Steps", "Fifth Machine", "Octave Lift", "Acid Runner",
    "Marolles Beat", "Sablon Bounce", "Night Cycle", "Midnight Tram", "Morning Mist Arp",
    "Porcelain Grid", "Azulejo Pattern", "Fountain Loop", "Neon Fountain", "Brussels Lab 16",
    "Turbine Arp", "Pipe Rhythm", "Sparkle Flow", "Deep Basin", "Iris Step",
    "Velvet Sequence", "Square March", "Triangle Spin", "Saw Escalator", "FM Sequence",
    "Dual Wave Arp", "Syncopated Drop", "Triplet Fountain", "Slow Cascade", "Rapid Spray",
    "Royal Garden", "Atom Matrix", "Clock Tower", "Grand Place Arp", "Encore Cascade"
};

constexpr float frac(int i, int mod, float scale) {
    return static_cast<float>((i * 37 + mod * 13) % 100) * 0.01f * scale;
}

inline PresetSpec makePreset(int cat, int idx) {
    const int g = cat * kPresetsPerCategory + idx;
    const int a = (idx + cat) % 5;
    const int b = (idx * 3 + cat + 1) % 5;
    const float v1 = frac(idx, 7, 1.0f);
    const float v2 = frac(idx + 19, 11, 1.0f);
    const float v3 = frac(idx + 41, 17, 1.0f);

    PresetSpec s{};
    s.category = cat;
    s.oscA = a;
    s.oscB = b;
    s.mix = 0.25f + 0.55f * v2;
    s.cutMode = (idx % 12 == 11) ? 1 : (idx % 15 == 14 ? 2 : 0);
    s.sync = idx % 3;

    if (cat == CatSynths) {
        s.name = kSynthNames[static_cast<size_t>(idx)];
        s.fm = (idx % 4 == 0) ? 0.22f + 0.35f * v1 : 0.06f + 0.24f * v1;
        s.cut = 0.34f + 0.52f * v2;
        s.fx = 0.20f + 0.42f * v3;
        s.motion = 0.12f + 0.36f * v1;
        s.level = 0.71f;
        s.spread = 0.14f + 0.48f * v3;
        s.attack = 0.004f + 0.035f * v1;
        s.decay = 0.18f + 0.55f * v2;
        s.sustain = 0.45f + 0.40f * (1.0f - v1 * 0.5f);
        s.release = 0.16f + 0.45f * v3;
        s.sub = 0.15f + 0.45f * v2;
        s.resonance = 0.18f + 0.38f * v1;
        s.body = 0.48f + 0.36f * v2;
        s.chorus = 0.18f + 0.42f * v3;
        s.delay = 0.08f + 0.24f * v1;
        s.morph = 0.22f * v2;
        s.noise = (idx % 5 == 0) ? 0.08f : 0.02f;
        s.glide = 0.0f;
        s.modFilter = 0.18f + 0.32f * v2;
        s.modPitch = 0.02f;
        s.arpMode = -1;
        s.arpRateDiv = 1;
        if (idx == 0) { // Preset d'ouverture signature Brussels Flow
            s.oscA = 1; s.oscB = 4; s.fm = 0.14f; s.cut = 0.52f; s.mix = 0.48f; s.fx = 0.32f; s.motion = 0.31f; s.level = 0.74f;
            s.spread = 0.20f; s.attack = 0.014f; s.decay = 0.30f; s.sustain = 0.73f; s.release = 0.59f; s.sub = 0.21f; s.cutMode = 0; s.sync = 0;
        }
    } else if (cat == CatPads) {
        s.name = kPadNames[static_cast<size_t>(idx)];
        s.fm = 0.04f + 0.22f * v1;
        s.cut = 0.32f + 0.44f * v2;
        s.fx = 0.48f + 0.44f * v3;
        s.motion = 0.28f + 0.48f * v1;
        s.level = 0.67f;
        s.spread = 0.35f + 0.55f * v2;
        s.attack = 0.22f + 0.85f * v1;
        s.decay = 0.65f + 1.20f * v2;
        s.sustain = 0.68f + 0.26f * v3;
        s.release = 0.75f + 1.90f * v1;
        s.sub = 0.20f + 0.35f * v3;
        s.resonance = 0.14f + 0.26f * v2;
        s.body = 0.62f + 0.30f * v1;
        s.chorus = 0.42f + 0.48f * v2;
        s.delay = 0.22f + 0.34f * v3;
        s.morph = 0.35f + 0.45f * v1;
        s.noise = 0.03f + 0.06f * v3;
        s.glide = 0.0f;
        s.modFilter = 0.22f + 0.28f * v1;
        s.modPitch = 0.03f + 0.05f * v2;
        s.arpMode = -1;
        s.arpRateDiv = 0;
    } else if (cat == CatLeads) {
        s.name = kLeadNames[static_cast<size_t>(idx)];
        s.fm = (idx % 3 == 0) ? 0.28f + 0.42f * v2 : 0.08f + 0.25f * v1;
        s.cut = 0.50f + 0.42f * v3;
        s.fx = 0.24f + 0.36f * v2;
        s.motion = 0.16f + 0.38f * v3;
        s.level = 0.70f;
        s.spread = 0.06f + 0.32f * v1;
        s.attack = 0.003f + 0.045f * v2;
        s.decay = 0.18f + 0.42f * v1;
        s.sustain = 0.65f + 0.30f * v3;
        s.release = 0.14f + 0.35f * v2;
        s.sub = 0.18f + 0.32f * v1;
        s.resonance = 0.24f + 0.44f * v2;
        s.body = 0.52f + 0.32f * v3;
        s.chorus = 0.15f + 0.35f * v1;
        s.delay = 0.24f + 0.38f * v2;
        s.morph = 0.15f + 0.35f * v3;
        s.noise = 0.02f + 0.05f * v1;
        s.glide = 0.025f + 0.075f * v2;
        s.modFilter = 0.24f + 0.36f * v3;
        s.modPitch = 0.04f + 0.08f * v1;
        s.arpMode = -1;
        s.arpRateDiv = 1;
    } else {
        s.name = kArpNames[static_cast<size_t>(idx)];
        s.fm = 0.12f + 0.40f * v1;
        s.cut = 0.42f + 0.48f * v2;
        s.fx = 0.30f + 0.45f * v3;
        s.motion = 0.22f + 0.45f * v2;
        s.level = 0.69f;
        s.spread = 0.16f + 0.40f * v1;
        s.attack = 0.002f + 0.012f * v2;
        s.decay = 0.11f + 0.24f * v1;
        s.sustain = 0.18f + 0.32f * v3;
        s.release = 0.10f + 0.26f * v2;
        s.sub = 0.14f + 0.28f * v3;
        s.resonance = 0.28f + 0.42f * v1;
        s.body = 0.44f + 0.30f * v2;
        s.chorus = 0.20f + 0.36f * v3;
        s.delay = 0.32f + 0.42f * v1;
        s.morph = 0.20f + 0.40f * v2;
        s.noise = 0.01f;
        s.glide = 0.0f;
        s.modFilter = 0.36f + 0.40f * v2;
        s.modPitch = 0.02f;
        s.arpMode = idx % 6;
        s.arpRateDiv = (idx % 4 == 3) ? 0 : (idx % 4 == 2 ? 2 : 1);
    }
    (void) g;
    return s;
}
} // namespace detail

inline const std::array<PresetSpec, kPresetCount>& allPresets() {
    static const std::array<PresetSpec, kPresetCount> table = [] {
        std::array<PresetSpec, kPresetCount> out{};
        for (int c = 0; c < NumCategories; ++c)
            for (int i = 0; i < kPresetsPerCategory; ++i)
                out[static_cast<size_t>(c * kPresetsPerCategory + i)] = detail::makePreset(c, i);
        return out;
    }();
    return table;
}

} // namespace mps
