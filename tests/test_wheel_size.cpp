#include "test_framework.h"

#include "gt4r/sim/launch.h"
#include "gt4r/app/menu_image_key.h"
#include "gt4r/menu/auto_art.h"
#include "gt4r/menu/wheel_size_shop.h"

#include <map>

using namespace gt4r;

namespace {
sim::WheelSize s2000() {
    sim::WheelSize stock;
    stock.axle[0] = {205 / 5, 55 / 5, 160}, stock.axle[1] = {225 / 5, 50 / 5, 160};
    return stock;
}
} // namespace

TEST(wheel_size_record) {
    menu::WheelFit f(s2000(), std::nullopt);
    std::array<u8, 0x178> r{};
    CHECK(!sim::WheelSize::read(r.data()) && !f.own() && f.changes() == 0);
    CHECK(f.step(menu::WheelFit::Rim, 0, 3));
    const auto a = f.own();
    CHECK(a && a->axle[0].rim_10 == 190 && a->axle[1] == s2000().axle[1]);
    a->write(r.data());
    CHECK(sim::WheelSize::read(r.data()) == a);
    r[0x171] ^= 1; // (a damaged one is none)
    CHECK(!sim::WheelSize::read(r.data()));
    sim::WheelSize::clear(r.data());
    for (u8 b : r) CHECK(int(b) == 0);
}

TEST(wheel_size_steps) {
    using F = menu::WheelFit;
    F f(s2000(), std::nullopt);
    // Every value both ways: sane sizes, and back where it began.
    for (int a = 0; a < 2; ++a)
        for (F::What w : {F::Width, F::Profile, F::Rim}) {
            int up = 0, down = 0;
            while (f.step(w, a, 1)) { ++up; CHECK(f.now.axle[a].sane() && up < 60); }
            while (f.step(w, a, -1)) { ++down; CHECK(f.now.axle[a].sane() && down < 90); }
            CHECK(up >= 5 && down > up);
            f.undo();
            CHECK(!f.own() && !f.changed());
        }
    // The rims change, the tires' diameter stays, the other axle too; each value costs once.
    f.step(F::Rim, 0, 3);
    CHECK(std::abs(f.now.axle[0].diameter_mm() - f.stock.axle[0].diameter_mm()) < 12 && f.changes() == 1);
    f.step(F::Width, 1, 4);
    CHECK(f.now.axle[1].width_mm() == 265 && f.now.axle[0].width_mm() == 205 && f.changes() == 2);
    // A profile chosen stays through the next change, the other axle's still follows.
    f.step(F::Profile, 1, 1);
    const int kept = f.now.axle[1].aspect();
    f.step(F::Width, 1, 1), f.step(F::Rim, 0, 1);
    CHECK(f.now.axle[1].aspect() == kept && f.now.own_profile[1] && !f.now.own_profile[0]);
    // Kept with the axle it is of, alone and beside a tune.
    std::array<u8, 0x178> r{};
    f.own()->write(r.data());
    CHECK(sim::WheelSize::read(r.data()) == f.own());
    sim::OwnSetup o = sim::OwnSetup::read(r.data());
    for (int which = 0; which < 4; ++which) {
        o.wheels->own_profile = {(which & 1) != 0, (which & 2) != 0}, o.tune.rev_100 = 80;
        o.write(r.data());
        CHECK(sim::OwnSetup::read(r.data()).wheels == o.wheels && sim::OwnSetup::read(r.data()).tune.rev_100 == 80);
    }
    // Back to the car's own costs nothing.
    F g(s2000(), f.own());
    g.to_stock();
    CHECK(g.changed() && g.changes() == 0 && !g.own());
    CHECK(menu::wheel_size_text(s2000().axle[1]) == "225/50 R16");
}

// GT Auto's pictures of ours: each there, and told apart by the menus.
TEST(auto_shop_pictures) {
    std::map<u64, std::string> seen;
    for (const char* n : {"engine", "suspension", "left", "right", "up", "down", "thumb", "chain", "chain_on", "cross", "triangle", "square", "circle"}) {
        const auto i = menu::auto_art(std::string(menu::kAutoArt) + n + ".png");
        CHECK(i && i->rgba.size() == size_t(i->width) * i->height && seen.emplace(image_key(*i), n).second);
    }
    CHECK(!menu::auto_art("image/gt4r/none.png") && !menu::auto_art("image/gtmode/bg.png"));
}

// The tune beside the size in the record's ten bytes: both kept, each changed alone, the first form still read and written.
TEST(own_setup_keeps_both) {
    std::vector<u8> r(0x178, 0);
    sim::WheelSize w;
    w.axle[0] = {47, 7, 190}, w.axle[1] = {53, 6, 185}, w.own_profile = {true, true};
    w.write(r.data());
    CHECK(r[0x16F] == 0x5A && sim::WheelSize::read(r.data()) == w);
    for (int rev : {0, 25, 87, 200, 255})
        for (int drop = 0; drop < 32; ++drop)
            for (int bangs = 0; bangs < 3; ++bangs) {
                sim::OwnSetup o = sim::OwnSetup::read(r.data());
                o.tune = {u8(rev), u8(drop), u8(bangs), (drop & 1) != 0};
                o.write(r.data());
                const sim::OwnSetup back = sim::OwnSetup::read(r.data());
                CHECK(back.tune == o.tune && back.wheels == w);
            }
    sim::WheelSize::clear(r.data());
    CHECK(!sim::WheelSize::read(r.data()) && sim::OwnSetup::read(r.data()).tune.rev_100 == 255);
    w.write(r.data());
    sim::OwnSetup o = sim::OwnSetup::read(r.data());
    CHECK(o.wheels == w && o.tune.rev_100 == 255);
    o.tune = {}, o.write(r.data());
    CHECK(r[0x16F] == 0x5A && sim::WheelSize::read(r.data()) == w);
    r[0x170] ^= 1;
    CHECK(!sim::WheelSize::read(r.data()));
    sim::WheelSize::clear(r.data());
    for (u32 i = 0x16E; i < 0x178; ++i) CHECK(r[i] == 0);
}

// The launch control beside the size and the tune in the same ten bytes; a damaged one is none.
TEST(own_setup_launch_control) {
    int caught = 0, tried = 0;
    for (int launch : {15, 16, 40, 45, 99, 128, 200})
        for (int wheels = 0; wheels < 5; ++wheels) {
            sim::OwnSetup o;
            if (wheels) {
                o.wheels = s2000();
                o.wheels->own_profile = {(wheels & 1) != 0, (wheels & 2) != 0}, o.wheels->axle[1].rim_10 = 185;
            }
            o.tune = {u8(wheels * 20), u8(wheels * 6), u8(wheels % 3), wheels % 2 == 1, u8(launch)};
            std::array<u8, 0x178> r{};
            o.write(r.data());
            const sim::OwnSetup back = sim::OwnSetup::read(r.data());
            CHECK(back.tune == o.tune && back.wheels == o.wheels);
            sim::WheelSize::clear(r.data());
            CHECK(sim::OwnSetup::read(r.data()).tune == o.tune && !sim::WheelSize::read(r.data()));
            o.write(r.data());
            for (int bit = 0; bit < 64; ++bit) {
                r[0x170 + size_t(bit / 8)] ^= u8(1 << bit % 8);
                ++tried, caught += sim::OwnSetup::read(r.data()).tune == sim::EngineTune{};
                r[0x170 + size_t(bit / 8)] ^= u8(1 << bit % 8);
            }
        }
    CHECK(caught > tried * 8 / 10);
}

TEST(launch_control_pedals) {
    using L = sim::Launch;
    L a;
    a.rpm = 4000;
    const auto on = [&](float brake, float throttle, bool own = false, float clutch = 0) { return a.step(true, brake, throttle, own, clutch), a.state == L::On; };
    CHECK(!on(0, 1) && !on(1, 1)); // the throttle first: the engine's own limit
    CHECK(!on(0, 0) && !on(1, 0) && a.state == L::Ready && on(1, 1) && on(0.5f, 1)); // brake, throttle
    CHECK(!on(1, 0) && a.state == L::Ready && on(1, 1)); // lifted and back on it
    CHECK(!on(0, 1) && !on(1, 1)); // the brake let go: gone, and not back without the order
    CHECK(!on(0, 0) && !on(1, 0));
    a.step(false, 1, 1, false, 0);
    CHECK(a.state == L::Off); // moving
    // With a clutch of his own: brake, clutch, throttle; until the clutch comes out.
    CHECK(!on(0, 0, true, 0) && !on(1, 0, true, 0) && a.state == L::Braked && !on(1, 0, true, 1) && a.state == L::Ready && on(1, 1, true, 1));
    CHECK(on(0, 1, true, 1) && !on(0, 1, true, 0.3f));
    CHECK(!on(0, 0, true, 0) && !on(1, 0, true, 0) && !on(1, 1, true, 0) && !on(1, 1, true, 1)); // the throttle before the clutch: no
    CHECK(!on(0, 0, true, 0) && !on(1, 0, true, 1) && on(1, 1, true, 1)); // both feet down at once
    a = {}; // a car without it
    CHECK(!on(1, 0) && !on(1, 1));
}
