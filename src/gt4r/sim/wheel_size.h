#pragma once

// A car's own wheel size, chosen at GT Auto (menu/wheel_size_shop.cpp): each axle's tire width, aspect and rim in the units
// of a TIRESIZE row, kept in bytes of the car's equipment record that nothing reads (+0x16E .. +0x177, zero in every record the
// game makes), so that it is saved with the garage's car, goes with it into a race and a replay, and belongs to that car alone.
// Without the mark the tires' own size serves, so a save made here still opens in a game that knows nothing of it.

#include "gt4r/sim/equipment.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>

namespace gt4r::sim {

struct WheelSize {
    struct Axle {
        u8 width_5 = 0, aspect_5 = 0, rim_10 = 0; // width / 5 mm, aspect / 5, the rim in tenths of an inch (as TIRESIZE above 60)
        bool operator==(const Axle&) const = default;
        int width_mm() const { return width_5 * 5; }
        int aspect() const { return aspect_5 * 5; }
        float rim_inches() const { return float(rim_10) * 0.1f; }
        float diameter_mm() const { return rim_inches() * 25.4f + 2.0f * float(width_mm()) * float(aspect()) * 0.01f; }
        // The aspect that keeps `diameter` mm across with this width and rim, in fives, 20 at the least.
        void keep_diameter(float diameter) {
            const float side = (diameter - rim_inches() * 25.4f) * 0.5f;
            aspect_5 = u8(std::clamp(int(std::lround(side / float(std::max(width_mm(), 5)) * 20.0f)), 4, 20));
        }
        bool sane() const { return width_5 >= 20 && width_5 <= 100 && aspect_5 >= 2 && aspect_5 <= 20 && rim_10 >= 100 && rim_10 <= 250; }
    };
    Axle axle[2]; // front, rear
    std::array<bool, 2> own_profile{}; // an axle's aspect was chosen by itself: a new rim or width leaves it
    bool operator==(const WheelSize&) const = default;

    // (kept with the engine's tune: OwnSetup below)
    static std::optional<WheelSize> read(const u8* record);
    void write(u8* record) const;
    static void clear(u8* record);
};

// The engine's tune chosen at GT Auto's engine shop: where it cuts, how far the engine falls before it fires again, and its bangs.
struct EngineTune {
    static constexpr int kGameDrop = 500; // rpm: the program's own limiter
    u8 rev_100 = 0; // the rev limit / 100 rpm (0: the engine's own)
    u8 drop_50 = 0; // the limiter's drop / 50 rpm (0: the program's 500), at most 31
    u8 bangs = 0;   // at the limiter: 0 none, 1 heard, 2 heard and seen
    bool shift_bang = false; // at a full throttle up-shift of the manual gearbox
    u8 launch_100 = 0; // the launch control's limit / 100 rpm (0: none; it needs the ECU upgrade: sim/launch.h)
    bool operator==(const EngineTune&) const = default;
    int drop() const { return drop_50 ? drop_50 * 50 : kGameDrop; }
};
constexpr int kBangStage = 2; // the turbine kit's stage from which the bangs are had

// What a car has of its own in the record's ten bytes, two forms: a size alone, as above and as it was first written; with a tune
// all of it in bits: the mark's two bytes, each axle's width (7), aspect (5) and rim (8), whether there is a size and its own profile
// (1 each: of both axles; of one alone the mark says which), the tune's limit (8), drop (5), bangs (2) and shift bang (1), and a sum (6).
// With a launch control a third: the mark's byte (from 0x80) has the profiles' two, whether there is a size and the launch's low four bits,
// the rest its high four in place of those two, and a sum of four.
struct OwnSetup {
    std::optional<WheelSize> wheels;
    EngineTune tune;

    static constexpr u32 kAt = 0x16E, kEnd = 0x178;
    static constexpr u8 kMark0 = 0x57, kSizeMark = 0x5A, kBitsMark = 0x5B, kFrontMark = 0x5C, kRearMark = 0x5D, kLaunchMark = 0x80;

    static OwnSetup read(const u8* record) {
        const u8* r = record + kAt;
        OwnSetup o;
        if (r[0] != kMark0) return o;
        if (r[1] == kSizeMark) {
            WheelSize s;
            u8 sum = r[9];
            s.own_profile = {r[9] == 1 || r[9] == 2, r[9] == 1 || r[9] == 4}; // (1, both, is all the first form knew)
            for (u32 a = 0; a < 2; ++a) {
                const u8* p = r + 2 + 3 * a;
                s.axle[a] = {p[0], p[1], p[2]};
                sum = u8(sum + p[0] + p[1] + p[2]);
            }
            if (sum == r[8] && s.axle[0].sane() && s.axle[1].sane()) o.wheels = s;
        } else if (r[1] == kBitsMark || r[1] == kFrontMark || r[1] == kRearMark) {
            u64 v = 0;
            for (u32 i = 0; i < 8; ++i) v |= u64(r[2 + i]) << (8 * i);
            if (sum_of(v) != v >> 58) return o;
            const auto take = [&v](u32 bits) {
                const u8 x = u8(v & ((1u << bits) - 1));
                v >>= bits;
                return x;
            };
            WheelSize s;
            for (WheelSize::Axle& x : s.axle) x.width_5 = take(7), x.aspect_5 = take(5), x.rim_10 = take(8);
            const bool sized = take(1) != 0;
            const bool own = take(1) != 0;
            s.own_profile = {own || r[1] == kFrontMark, own || r[1] == kRearMark};
            if (sized && s.axle[0].sane() && s.axle[1].sane()) o.wheels = s;
            o.tune.rev_100 = take(8), o.tune.drop_50 = take(5), o.tune.bangs = std::min<u8>(take(2), 2), o.tune.shift_bang = take(1) != 0;
        } else if (r[1] >= kLaunchMark) {
            u64 v = 0;
            for (u32 i = 0; i < 8; ++i) v |= u64(r[2 + i]) << (8 * i);
            if (short_sum(v, r[1]) != v >> 60) return o;
            const auto take = [&v](u32 bits) {
                const u8 x = u8(v & ((1u << bits) - 1));
                v >>= bits;
                return x;
            };
            WheelSize s;
            for (WheelSize::Axle& x : s.axle) x.width_5 = take(7), x.aspect_5 = take(5), x.rim_10 = take(8);
            s.own_profile = {(r[1] & 1) != 0, (r[1] & 2) != 0};
            if ((r[1] & 4) && s.axle[0].sane() && s.axle[1].sane()) o.wheels = s;
            o.tune.rev_100 = take(8), o.tune.drop_50 = take(5), o.tune.bangs = std::min<u8>(take(2), 2), o.tune.shift_bang = take(1) != 0;
            o.tune.launch_100 = u8(take(4) << 4 | (r[1] >> 3 & 15));
        }
        return o;
    }
    void write(u8* record) const {
        u8* r = record + kAt;
        std::fill(r, record + kEnd, u8(0));
        if (tune == EngineTune{}) {
            if (!wheels) return;
            r[0] = kMark0, r[1] = kSizeMark;
            const auto& own = wheels->own_profile;
            u8 sum = r[9] = own[0] && own[1] ? 1 : own[0] ? 2 : own[1] ? 4 : 0;
            for (u32 a = 0; a < 2; ++a) {
                u8* p = r + 2 + 3 * a;
                p[0] = wheels->axle[a].width_5, p[1] = wheels->axle[a].aspect_5, p[2] = wheels->axle[a].rim_10;
                sum = u8(sum + p[0] + p[1] + p[2]);
            }
            r[8] = sum;
            return;
        }
        u64 v = 0;
        u32 at = 0;
        const auto put = [&](u32 x, u32 bits) { v |= u64(x & ((1u << bits) - 1)) << at, at += bits; };
        const WheelSize s = wheels.value_or(WheelSize{});
        for (const WheelSize::Axle& x : s.axle) put(x.width_5, 7), put(x.aspect_5, 5), put(x.rim_10, 8);
        if (tune.launch_100) {
            put(tune.rev_100, 8), put(tune.drop_50, 5), put(tune.bangs, 2), put(tune.shift_bang, 1), put(tune.launch_100 >> 4, 4);
            r[0] = kMark0, r[1] = u8(kLaunchMark | (tune.launch_100 & 15) << 3 | wheels.has_value() << 2 | s.own_profile[1] << 1 | s.own_profile[0]);
            v |= short_sum(v, r[1]) << 60;
            for (u32 i = 0; i < 8; ++i) r[2 + i] = u8(v >> (8 * i));
            return;
        }
        put(wheels.has_value(), 1), put(s.own_profile[0] && s.own_profile[1], 1);
        put(tune.rev_100, 8), put(tune.drop_50, 5), put(tune.bangs, 2), put(tune.shift_bang, 1);
        v |= sum_of(v) << 58;
        r[0] = kMark0, r[1] = s.own_profile[0] == s.own_profile[1] ? kBitsMark : s.own_profile[0] ? kFrontMark : kRearMark;
        for (u32 i = 0; i < 8; ++i) r[2 + i] = u8(v >> (8 * i));
    }

private:
    static u64 short_sum(u64 v, u8 mark) {
        v &= (u64(1) << 60) - 1;
        u64 sum = 5 + (mark & 15) * 3 + (mark >> 4);
        for (; v; v >>= 4) sum = sum * 3 + (v & 15);
        return (sum ^ sum >> 4 ^ sum >> 8) & 15;
    }
    static u64 sum_of(u64 v) {
        v &= (u64(1) << 58) - 1;
        u64 sum = 21;
        for (; v; v >>= 6) sum += v & 63;
        return sum & 63;
    }
};

inline std::optional<WheelSize> WheelSize::read(const u8* record) { return OwnSetup::read(record).wheels; }
inline void WheelSize::write(u8* record) const {
    OwnSetup o = OwnSetup::read(record);
    o.wheels = *this, o.write(record);
}
inline void WheelSize::clear(u8* record) {
    OwnSetup o = OwnSetup::read(record);
    o.wheels.reset(), o.write(record);
}

// An axle's size as a TIRESIZE row gives it (its rim in inches below 61, else in tenths).
inline std::optional<WheelSize::Axle> wheel_size_of_row(ByteSpan row) {
    if (row.size() < 4 || !row[3] || !row[2]) return std::nullopt;
    return WheelSize::Axle{row[3], row[0], row[2] < 61 ? u8(std::min(255, row[2] * 10)) : row[2]};
}
// The size a record's fitted tires have by themselves; none when the database lacks their rows.
inline std::optional<WheelSize> tire_row_sizes(db::SpecDb& db, const Equipment& eq) {
    const db::Table* sizes = db.table("TIRESIZE");
    if (!sizes) return std::nullopt;
    WheelSize s;
    for (u32 a = 0; a < 2; ++a) {
        const db::PartId tire = eq.part(a == 0 ? Equipment::FrontTire : Equipment::RearTire);
        if (tire == db::kNoPart) return std::nullopt;
        const ByteSpan r = db::part_row(db, tire);
        if (r.size() < 4) return std::nullopt;
        const std::optional<WheelSize::Axle> one = wheel_size_of_row(sizes->row(rd32(r, 0)));
        if (!one) return std::nullopt;
        s.axle[a] = *one;
    }
    return s;
}

} // namespace gt4r::sim
