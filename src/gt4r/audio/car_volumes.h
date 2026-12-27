#pragma once
// Ours: how loud each kind of a car's sound is in a race, chosen in Settings > Audio ([audio] car_* of config.ini). 1: as the game mixes it.

#include <algorithm>
#include <array>
#include <cstddef>

namespace gt4r::audio {

struct CarVolumes {
    enum Kind : size_t {
        Engine,
        Exhaust,
        Turbo,   // the spool and the blow-off valve
        Gearbox, // the whine
        Bangs,   // the exhaust's: the game's own and a tuned car's
        Tires,   // the squeal, the loose ground, the kerbs
        Wind,    // the wind, the cabin's rush and the road's roar
        Knocks,  // contacts and landings
        Rivals,  // everything of the cars the camera does not follow, on top of the above
        kKinds
    };
    struct Row {
        const char* key; // in config.ini
        const char* es;
        const char* en;
        float most; // the slider's end
    };
    static constexpr std::array<Row, kKinds> kRows{{{"car_engine", "Motor", "Engine", 2.0f},
                                                    {"car_exhaust", "Escape", "Exhaust", 2.0f},
                                                    {"car_turbo", "Turbo y v\xC3\xA1lvula", "Turbo and blow-off valve", 3.0f},
                                                    {"car_gearbox", "Transmisi\xC3\xB3n (zumbido de la caja)", "Gearbox whine", 2.0f},
                                                    {"car_bangs", "Explosiones del escape", "Exhaust bangs", 3.0f},
                                                    {"car_tires", "Cubiertas", "Tires", 2.0f},
                                                    {"car_wind", "Viento y rodadura", "Wind and road noise", 2.0f},
                                                    {"car_knocks", "Golpes", "Knocks", 2.0f},
                                                    {"car_rivals", "Autos rivales", "Other cars", 2.0f}}};

    std::array<float, kKinds> level = [] {
        std::array<float, kKinds> a{};
        a.fill(1.0f);
        return a;
    }();
    float operator[](Kind k) const { return level[k]; }
    // The turbo's level, whose gain is `here` in this view and `inside` from the driver's seat. The game has it all but silent, and
    // mutes it from behind the car: above 1 the seat's is added in every view, eight times over a slider's 100%, up to full level.
    float turbo(float here, float inside) const {
        const float v = level[Turbo], base = here * v;
        return v <= 1 ? base : std::max(base, std::min(base + inside * (v - 1) * 8, 1.0f));
    }
    // Those of a car: the others' turned by Rivals.
    CarVolumes of(bool rival) const {
        CarVolumes v = *this;
        if (rival)
            for (float& l : v.level) l *= level[Rivals];
        return v;
    }
    bool operator==(const CarVolumes&) const = default;
};

// The player's, which every race's sound follows each step (the program's one thread for both the pages and the race).
inline CarVolumes& car_volumes() {
    static CarVolumes v;
    return v;
}

} // namespace gt4r::audio
