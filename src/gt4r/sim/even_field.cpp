#include "gt4r/sim/even_field.h"

#include "gt4r/sim/car_spec.h"

#include <algorithm>
#include <cmath>

namespace gt4r::sim {

bool even_out(db::SpecDb& db, const Program& program, const Showroom& room, const Equipment& mine, Equipment& rival, float most_ps) {
    const std::optional<ShowroomFigures> want = room.figures(mine), was = room.figures(rival);
    if (!want || !was || want->weight <= 0 || was->weight <= 0) return false;
    float ps = want->power.host();
    const float from = was->power.host();
    if (!(ps > 1) || !(from > 1)) return false;
    if (most_ps > 0) ps = std::min(ps, most_ps);
    Equipment out = rival;
    // The engine row's own factor stands where the equipment gives none.
    Spec s;
    build_spec(db, program, out, 0, s);
    float factor = s.h(0x108) ? float(s.h(0x108)) : 1000.0f;
    float now = from;
    for (int i = 0; i < 3 && std::fabs(now - ps) > ps * 0.002f; ++i) { // (the figure is not quite in proportion: its losses are)
        factor = std::clamp(factor * ps / now, 50.0f, 60000.0f);
        out.set_h(Equipment::OutputFactor, u16(std::lround(factor)));
        const std::optional<ShowroomFigures> f = room.figures(out);
        if (!f || !(f->power.host() > 1)) return false;
        now = f->power.host();
    }
    const float share = float(out.b(Equipment::WeightPct) ? out.b(Equipment::WeightPct) : 100) * float(want->weight) / float(was->weight);
    out.set_b(Equipment::WeightPct, u8(std::clamp(int(std::lround(share)), 30, 250)));
    // Its top speed goes with the cube root of its power.
    if (const u16 final = out.h(Equipment::FinalDrive)) {
        const u16 v = u16(std::clamp(std::lround(float(final) * std::cbrt(from / now)), 1000L, 9000L));
        out.set_h(Equipment::FinalDrive, v), out.set_h(Equipment::FinalDrive2, v);
    }
    rival = out;
    return true;
}

void drive_harder(ai::Pace& pace, int level) {
    // (past about 102 % the drivers only leave the road: the top level is as fast as they are safe)
    const float k = float(std::clamp(level, -15, 15)) / 15;
    const auto share = [](u8 now, float percent) { return u8(std::clamp(int(std::lround(float(now ? now : 100) * percent / 100)), 50, 150)); };
    for (size_t i = 0; i < 4; ++i) {
        pace.throttle[i] = share(pace.throttle[i], std::min(97 + 5 * k, 100.0f));
        pace.brake[i] = share(pace.brake[i], 94 + 8 * k);
        pace.corner[i] = share(pace.corner[i], 96 + 6 * k);
    }
}

} // namespace gt4r::sim
