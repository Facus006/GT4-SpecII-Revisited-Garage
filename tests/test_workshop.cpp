// GT Auto's engine shop (menu/workshop.h): every car's engine, turbine kit, gearbox and drivetrain in a few cars.

#include "test_framework.h"
#include "menu_run_flow.h"

#include "gt4r/menu/game_internal.h"
#include "gt4r/menu/runtime.h"
#include "gt4r/menu/battle_cars.h"
#include "gt4r/menu/workshop.h"

#include "gt4r/sim/car_spec.h"
#include "gt4r/sim/even_field.h"
#include "gt4r/sim/wheel_size.h"

#include <filesystem>
#include <cmath>
#include <cstring>

using namespace gt4r;

TEST(disc_workshop_every_car) {
    Disc* disc = gt4_disc();
    if (!disc) SKIP("no Gran Turismo 4 disc");
    Flow f(*disc, "US");
    if (!f.rt->booted()) f.rt->boot();
    menu::Database& d = menu::natives_of(*f.rt)->db();
    menu::GameState& g = f.rt->game();
    CHECK(d.db != nullptr && !d.cars.empty());
    int hosts = 0;
    for (size_t h = 0; h < d.cars.size() && hosts < 4; h += 190, ++hosts) {
        g.garage.assign(1, {});
        g.garage[0].used = true, g.garage[0].car = d.cars[h].label, g.garage[0].record.emplace();
        g.riding_car = 0, g.money = 100'000'000;
        CHECK(menu::set_car(d, *g.garage[0].record, d.cars[h].label, 0));
        const menu::CarRecord sold = *g.garage[0].record;
        int n[4] = {}, bad = 0;
        for (const db::CarEntry& c : d.cars)
            for (int k = 0; k < menu::Workshop::kKinds; ++k) {
                menu::Workshop w(d, g);
                const auto kind = menu::Workshop::Kind(k);
                if (!w.gives(kind, c.label)) continue;
                ++n[k];
                w.take(kind, c.label);
                const menu::Workshop::Figures a = w.after();
                if (!(a.ps > 0 && a.ps < 5000 && a.kgfm > 0 && a.weight > 0) || w.chosen(kind) < 0 || (w.changed() && w.price() < 0)) {
                    if (++bad < 10) std::printf("  %s in %s, %d: %.1f PS %.1f kgfm %d kg, chosen %d\n", c.label.c_str(), d.cars[h].label.c_str(), k, double(a.ps), double(a.kgfm), a.weight, w.chosen(kind));
                }
            }
        std::printf("  %s: %d engines, %d turbos, %d gearboxes, %d drivetrains, %d wrong\n", d.cars[h].label.c_str(), n[0], n[1], n[2], n[3], bad);
        CHECK(bad == 0);
        // Bought, then everything as sold again: the parts the car came with.
        const auto part = [](const menu::CarRecord& r, int at) {
            u64 v;
            std::memcpy(&v, r.sheet(0) + at, 8);
            return v;
        };
        const std::string donor = d.cars[(h + 57) % d.cars.size()].label;
        menu::Workshop w(d, g);
        if (w.gives(menu::Workshop::Engine, donor)) w.take(menu::Workshop::Engine, donor);
        const bool changed = w.changed();
        const int price = w.price();
        const s64 money = g.money;
        CHECK(w.buy() && g.money == money - price && !w.changed());
        CHECK(menu::Workshop(d, g).donor(menu::Workshop::Engine) == donor || !changed || part(*g.garage[0].record, 0x38) != part(sold, 0x38));
        w.stock();
        CHECK(w.buy());
        for (int at : {0x38, 0x40, 0x48, 0xB0, 0xD8, 0x108}) CHECK(part(*g.garage[0].record, at) == part(sold, at));
    }
    CHECK(hosts == 4);
}

// The engine's tune on every car: the limit where it was set, no power from revs alone, less from a low limit, the output's percents.
TEST(disc_workshop_stock_every_car) {
    Disc* disc = gt4_disc();
    if (!disc) SKIP("no Gran Turismo 4 disc");
    Flow f(*disc, "US");
    if (!f.rt->booted()) f.rt->boot();
    menu::Database& d = menu::natives_of(*f.rt)->db();
    menu::GameState& g = f.rt->game();
    int bad = 0, donors = 0, ecu = 0;
    for (const db::CarEntry& c : d.cars) {
        g.garage.assign(1, {});
        g.garage[0].used = true, g.garage[0].car = c.label, g.garage[0].record.emplace();
        g.riding_car = 0, g.money = 100'000'000;
        CHECK(menu::set_car(d, *g.garage[0].record, c.label, 0));
        menu::Workshop w(d, g);
        const menu::Workshop::Figures was = w.before();
        w.stock();
        const menu::Workshop::Figures is = w.after();
        // (A car as sold is already so; the 55 of Spec II without a parts row under their label too.)
        if (w.changed() || is.ps != was.ps || is.weight != was.weight || is.ps < 0.5f) {
            if (++bad < 10) std::printf("  %s: %.1f PS %d kg, stock %.1f PS %d kg\n", c.label.c_str(), double(was.ps), was.weight, double(is.ps), is.weight);
        }
        donors += w.gives(menu::Workshop::Engine, c.label);
        // The launch control's lock: open only once the car has the part.
        const menu::Workshop::Ecu before = w.ecu();
        CHECK(before != menu::Workshop::Ecu::Fitted);
        if (before != menu::Workshop::Ecu::ForSale) continue;
        for (const auto& [code, kind] : menu::car_part_list(d, c.label))
            if (code != ~u64(0) && int(code >> 32) == 18) menu::fit_part(d, *g.garage[0].record, 18, code, kind);
        ecu += menu::Workshop(d, g).ecu() == menu::Workshop::Ecu::Fitted;
    }
    std::printf("  %zu cars, %d engines to give, %d with the ECU bought, %d wrong\n", d.cars.size(), donors, ecu, bad);
    CHECK(bad == 0 && ecu > 500);
}

TEST(disc_workshop_tune_every_car) {
    Disc* disc = gt4_disc();
    if (!disc) SKIP("no Gran Turismo 4 disc");
    Flow f(*disc, "US");
    if (!f.rt->booted()) f.rt->boot();
    menu::Database& d = menu::natives_of(*f.rt)->db();
    menu::GameState& g = f.rt->game();
    int cars = 0, bad = 0;
    for (const db::CarEntry& c : d.cars) {
        g.garage.assign(1, {});
        g.garage[0].used = true, g.garage[0].car = c.label, g.garage[0].record.emplace();
        g.riding_car = 0, g.money = 100'000'000;
        if (!menu::set_car(d, *g.garage[0].record, c.label, 0)) continue;
        menu::Workshop w(d, g);
        const float ps = w.after().ps;
        if (ps < 1) continue;
        ++cars;
        const int own = w.own_rev_limit();
        if (own < 3000) continue; // (the first motor carriages)
        const auto limit = [&] {
            sim::Equipment eq;
            menu::Workshop fitted = w;
            CHECK(fitted.buy());
            std::memcpy(eq.bytes.data(), g.garage[0].record->active(), sim::Equipment::kSize);
            sim::Spec s;
            sim::build_spec(*d.db, d.program, eq, 0, s);
            return sim::spec_figures(s).rev_limit_rpm;
        };
        const auto fail = [&](const char* what, float a, float b) { if (++bad < 12) std::printf("  %s: %s %.1f %.1f (own %d)\n", c.label.c_str(), what, double(a), double(b), own); };
        w.set_rev_limit(own + 2000);
        if (limit() != own + 2000) fail("limit", float(limit()), float(own + 2000));
        if (w.after().ps > ps * 1.16f || w.after().ps < ps * 0.99f) fail("power, higher limit", ps, w.after().ps);
        w.set_rev_limit(own - 1500);
        if (limit() != std::max(own - 1500, 1000) || w.after().ps > ps * 1.01f) fail("lower limit", ps, w.after().ps);
        w.set_rev_limit(own);
        w.set_power(150);
        if (std::fabs(w.after().ps / ps - 1.45f) > 0.1f || w.power() != 150) fail("150 %", ps, w.after().ps);
        w.set_power(100);
        if (std::fabs(w.after().ps - ps) > 0.1f) fail("100 %", ps, w.after().ps);
        CHECK(w.tune() == sim::EngineTune{});
    }
    std::printf("  %d cars, %d wrong\n", cars, bad);
    CHECK(cars > 600 && bad == 0);
}

// GT Auto's pages of ours over the game's: a wheel and a size bought together, left without buying, the suspension's button only with
// a suspension that can be set, and its height the settings page's own.
TEST(disc_auto_shop_pages) {
    Disc* disc = gt4_disc();
    if (!disc) SKIP("no Gran Turismo 4 disc");
    Flow f(*disc, "US");
    CHECK(f.gt_mode_with_a_car(100000));
    using menu::Key;
    menu::GameState& g = f.rt->game();
    menu::Database& d = menu::natives_of(*f.rt)->db();
    auto& entry = g.garage[size_t(g.riding_car)];
    entry.car = "s2000_us_01";
    CHECK(menu::set_car(d, *entry.record, entry.car, 0));
    f.map_focus("GTAuto");
    f.press({Key::Accept});
    CHECK(f.page() == "GTAutoRoot" && f.focus() == "Wash");
    // The keys go where the buttons are.
    f.press({Key::Right});
    CHECK(f.focus() == "Workshop");
    f.press({Key::Down});
    CHECK(f.focus() == "Oil");
    f.press({Key::Up});
    CHECK(f.focus() == "Workshop");
    f.press({Key::Left});
    CHECK(f.focus() == "Wash");
    f.press({Key::Down}); // (as sold: no suspension to set)
    CHECK(f.focus() != "Suspension");
    const auto shop = [&] {
        f.focus_on("Wheel");
        f.press({Key::Accept, Key::Accept, Key::Accept});
        CHECK(f.page() == "WheelMakerRoot" && f.rt->own_shown());
    };
    shop();
    const menu::CarRecord sold = *entry.record;
    const s64 money = g.money;
    f.press({Key::Right, Key::R2, Key::Down, Key::Down, Key::Right, Key::Right, Key::R1, Key::Right});
    CHECK(entry.record->bytes == sold.bytes && g.money == money);
    f.press({Key::Cancel});
    CHECK(f.page() == "GTAutoRoot" && entry.record->bytes == sold.bytes && g.money == money);
    shop();
    f.press({Key::Right, Key::R2, Key::Down, Key::Down, Key::Right, Key::Right, Key::R1, Key::Right, Key::Accept});
    CHECK(money - g.money == 500 + 500 + 500 && entry.record->wheel(0) != -1);
    for (int s = 0; s < 3; ++s) {
        const auto w = sim::WheelSize::read(entry.record->sheet(s));
        CHECK(w && w->axle[0].width_mm() == 215 && w->axle[0].rim_10 == 160 && w->axle[1].rim_10 == 180 && w->axle[1].width_mm() == 225);
    }
    f.press({Key::Circle, Key::Accept}); // the car's own size again, for nothing
    CHECK(money - g.money == 1500 && !sim::WheelSize::read(entry.record->active()));
    f.press({Key::Cancel});
    // A suspension that can be set.
    for (const auto& [code, kind] : menu::car_part_list(d, entry.car))
        if (int(code >> 32) == 3 && kind == 3) menu::fit_part(d, *entry.record, 3, code, kind);
    f.frames(5);
    f.focus_on("Wash");
    f.press({Key::Down});
    CHECK(f.focus() == "Suspension");
    f.press({Key::Accept});
    CHECK(f.page() == "WheelMakerRoot" && f.rt->own_shown());
    const auto height = [&](int a) { return int(entry.record->active()[(a ? 0x13E : 0x13C)] | entry.record->active()[(a ? 0x13F : 0x13D)] << 8); };
    const int front = height(0), rear = height(1);
    f.press({Key::Left, Key::Left, Key::Left, Key::R1, Key::Left}); // front 3 lower, then both 1
    CHECK(height(0) == front);
    f.press({Key::Accept});
    std::printf("  height %d / %d -> %d / %d\n", front, rear, height(0), height(1));
    CHECK(height(0) == front - 4 && height(1) == rear - 1);
    sim::Equipment eq;
    std::copy_n(entry.record->active(), sim::Equipment::kSize, eq.bytes.begin());
    sim::Spec spec;
    sim::build_spec(*d.db, d.program, eq, 1, spec);
    CHECK(int(spec.b(0x9A) | spec.b(0x9B) << 8) == front - 4 && int(spec.b(0x9C) | spec.b(0x9D) << 8) == rear - 1); // the race's
    // As low and as high as the player likes, the settings page's range the same; the race's car stands and drives.
    const script::Value range = [&] {
        script::Vm& vm = f.rt->vm();
        const auto car = vm.attribute(vm.attribute(vm.lookup("main::game"), "garage"), "riding_car");
        return vm.call(vm.attribute(car, "getSuspensionRange"), std::vector<script::Value>{});
    }();
    CHECK(range.items() && (*range.items())[0].to_string() == "5" && (*range.items())[1].to_string() == "350" && (*range.items())[2].to_string() == "5" && (*range.items())[3].to_string() == "350");
    const int middle = height(0);
    for (const Key way : {Key::Left, Key::Right}) {
        for (int i = 0; i < 400; ++i) f.press({way});
        f.press({Key::Accept});
        CHECK(height(0) == (way == Key::Left ? menu::kLowestRide : menu::kHighestRide - (rear - 1 - middle)));
    }
    std::printf("  highest %d / %d\n", height(0), height(1));
    const int kept = height(0);
    f.press({Key::Left, Key::Cancel});
    CHECK(f.page() == "GTAutoRoot" && height(0) == kept);
    CHECK(f.clean());
}

// The 2 Player Battle's own cars (menu/battle_cars.h): every car of the disc is built and kept as it is.
TEST(disc_battle_cars) {
    Disc* disc = gt4_disc();
    if (!disc) SKIP("no Gran Turismo 4 disc");
    const std::string dir = (std::filesystem::temp_directory_path() / "gt4r_battle_cars").string();
    std::filesystem::remove_all(dir), std::filesystem::create_directories(dir);
    int bad = 0, sets = 0, tires = 0, heights = 0, limited = 0;
    std::vector<menu::BattleCars::Kept> kept;
    for (int run = 0; run < 2; ++run) {
        Flow f(*disc, "US");
        if (!f.rt->booted()) f.rt->boot();
        menu::GameNatives& n = *menu::natives_of(*f.rt);
        menu::Database& d = n.db();
        n.config.data_dir = dir;
        menu::BattleCars battle(n);
        if (run) { // read back as it was written
            const auto& now = battle.mine();
            CHECK(now.size() == kept.size());
            for (size_t i = 0; i < std::min(now.size(), kept.size()); ++i)
                CHECK(now[i].name == kept[i].name && now[i].car == kept[i].car && now[i].record.bytes == kept[i].record.bytes && now[i].drive.tire == kept[i].drive.tire && now[i].drive.aids == kept[i].drive.aids);
            CHECK(battle.forget(0) && battle.mine().size() + 1 == kept.size());
            break;
        }
        const size_t cars_before = f.rt->game().garage.size();
        const s64 money = f.rt->game().money;
        for (const db::CarEntry& c : d.cars) {
            menu::CarRecord sold;
            CHECK(menu::set_car(d, sold, c.label, 0));
            const auto b = battle.build(c.label, sold);
            CHECK(b != nullptr);
            if (!b) continue;
            const float ps = b->figures().ps;
            if (b->has_sizes()) b->step_size(menu::WheelFit::Width, 0, 2), b->step_size(menu::WheelFit::Rim, 1, 1), sets += b->changed();
            b->set_wheel(1, 2);
            if (b->wheel_label() != b->brands()[1].wheels[2]) ++bad;
            b->set_wheel(-1, 0);
            tires += !b->tires().empty();
            if (b->suspensions() > 1) b->set_suspension(b->suspensions() - 1);
            if (b->height_can_set()) {
                b->set_height(0, 20), b->set_height(1, 200), ++heights;
                if (b->height(0) != 20 || b->height(1) != 200) ++bad;
            }
            if (std::fabs(b->figures().ps - ps) > 0.01f) ++bad; // (wheels and suspension leave the engine alone)
            // (GT Auto's pages over it: what they are given is what they put back)
            menu::WheelPage w = b->wheel_page();
            menu::HeightPage h = b->height_page();
            const menu::CarRecord as = b->record;
            b->put(w), b->put(h);
            if (b->record.bytes != as.bytes && ++bad < 12) {
                std::printf("  %s: the pages change", c.label.c_str());
                for (size_t i = 0; i < as.bytes.size(); ++i)
                    if (as.bytes[i] != b->record.bytes[i]) std::printf(" %zx %02x>%02x", i, as.bytes[i], b->record.bytes[i]);
                std::printf(" (kit %d of %d)\n", h.kit, b->suspensions());
            }
            limited += h.can_set();
            if (kept.size() < 40) {
                const menu::BattleDrive how{true, int(kept.size() % 3), int(kept.size() % 12) - 1};
                CHECK(battle.keep("auto " + std::to_string(kept.size()), c.label, b->record, how));
                kept.push_back({"auto " + std::to_string(kept.size()), c.label, b->record, how});
            }
        }
        CHECK(battle.keep("auto 3", kept[3].car, kept[3].record, kept[3].drive) && battle.mine().size() == kept.size()); // (the same name: one)
        CHECK(f.rt->game().garage.size() == cars_before && f.rt->game().money == money);
        std::printf("  %zu cars: %d with sizes, %d with tires, %d heights, %d pages, %d wrong\n", d.cars.size(), sets, tires, heights, limited, bad);
    }
    CHECK(bad == 0);
    // A file cut short is put aside, not read.
    std::filesystem::resize_file(dir + "/battle_cars.dat", 900);
    {
        Flow f(*disc, "US");
        if (!f.rt->booted()) f.rt->boot();
        menu::GameNatives& n = *menu::natives_of(*f.rt);
        n.config.data_dir = dir;
        menu::BattleCars battle(n);
        CHECK(battle.mine().empty() && std::filesystem::exists(dir + "/battle_cars.bad"));
    }
    std::filesystem::remove_all(dir);
}

// Arcade's single race with a kept car: every car of the disc, as an opponent, gets its power and weight (sim/even_field.h).
TEST(disc_even_opponents_every_car) {
    Disc* disc = gt4_disc();
    if (!disc) SKIP("no Gran Turismo 4 disc");
    Flow f(*disc, "US");
    if (!f.rt->booted()) f.rt->boot();
    menu::Database& d = menu::natives_of(*f.rt)->db();
    const sim::Showroom& room = *d.showroom();
    int cars = 0, power = 0, weight = 0, left = 0;
    for (const char* own : {"integra_r_98", "viper_gts_99"}) {
        sim::Equipment mine;
        CHECK(sim::stock_equipment(*d.db, own, mine));
        const auto want = room.figures(mine);
        CHECK(want.has_value());
        for (const db::CarEntry& c : d.cars) {
            sim::Equipment eq;
            if (!sim::stock_equipment(*d.db, c.label, eq)) continue;
            const auto was = room.figures(eq);
            if (!was || !(was->power.host() > 30)) continue; // (the first motor carriages)
            const float heavier = float(want->weight) / float(was->weight);
            if (heavier > 2.4f || heavier < 0.35f) continue; // (never picked: game_natives.cpp PickUpEnemyCars)
            ++cars;
            if (!sim::even_out(*d.db, d.program, room, mine, eq)) { ++left; continue; }
            const auto now = room.figures(eq);
            if (std::fabs(now->power.host() / want->power.host() - 1) > 0.006f && ++power < 8) std::printf("  %s: %.1f PS, not %.1f\n", c.label.c_str(), double(now->power.host()), double(want->power.host()));
            if (std::fabs(float(now->weight) / float(want->weight) - 1) > 0.02f && ++weight < 8) std::printf("  %s: %d kg, not %d\n", c.label.c_str(), now->weight, want->weight);
        }
    }
    std::printf("  %d opponents, %d left as they were, %d with another power, %d with another weight\n", cars, left, power, weight);
    CHECK(cars > 1200 && left == 0 && power <= 2 && weight == 0);
    sim::ai::Pace easy, usual, hard;
    sim::drive_harder(easy, -15), sim::drive_harder(usual, 0), sim::drive_harder(hard, 15);
    for (size_t i = 0; i < 4; ++i) CHECK(easy.corner[i] < usual.corner[i] && usual.corner[i] < hard.corner[i] && easy.brake[i] < usual.brake[i] && usual.brake[i] < hard.brake[i]);
}

// A kept car's paint, wing and weight: every car's, and the kept cars' names, copies and laps.
TEST(disc_kept_cars_body) {
    Disc* disc = gt4_disc();
    if (!disc) SKIP("no Gran Turismo 4 disc");
    const std::string dir = (std::filesystem::temp_directory_path() / "gt4r_kept_cars").string();
    std::filesystem::remove_all(dir), std::filesystem::create_directories(dir);
    Flow f(*disc, "US");
    if (!f.rt->booted()) f.rt->boot();
    menu::GameNatives& n = *menu::natives_of(*f.rt);
    n.config.data_dir = dir;
    menu::BattleCars battle(n);
    int lighter = 0, winged = 0, bad = 0, plain = 0;
    for (const db::CarEntry& c : n.db().cars) {
        menu::CarRecord sold;
        CHECK(menu::set_car(n.db(), sold, c.label, 0));
        const auto b = battle.build(c.label, sold);
        if (!b) continue;
        const int kg = b->figures().weight;
        CHECK(!b->paints().empty());
        b->set_paint(int(b->paints().size()) - 1);
        if (b->paint() != int(b->paints().size()) - 1) ++bad;
        int last = kg;
        for (int s = 1; s < b->weights(); ++s) {
            b->set_weight(s);
            if (b->weight() != s || (kg > 0 && b->figures().weight >= last)) ++bad;
            last = b->figures().weight;
        }
        lighter += b->weights() > 1, plain += b->weights() < 2;
        if (b->wings().size() > 1) {
            ++winged;
            b->set_wing(b->wings().back());
            if (b->wing() != b->wings().back()) ++bad;
            b->set_wing("");
        }
        b->set_weight(0), b->set_paint(0);
        if (kg > 0 && b->figures().weight != kg) ++bad;
    }
    std::printf("  %d cars with weight stages, %d without, %d take a wing, %d wrong\n", lighter, plain, winged, bad);
    CHECK(bad == 0 && lighter > 300 && winged > 300);

    menu::CarRecord r;
    CHECK(menu::set_car(n.db(), r, "integra_r_98", 0));
    CHECK(battle.keep("Uno", "integra_r_98", r, {}) && battle.keep("Dos", "integra_r_98", r, {}));
    CHECK(battle.duplicate(0) == 1 && battle.mine()[1].name == "Uno 2" && battle.duplicate(1) == 2 && battle.mine()[2].name == "Uno 3");
    CHECK(!battle.rename(0, "Dos") && battle.rename(0, "Tres") && battle.find("Uno") < 0 && battle.find("Tres") == 0);
    battle.use(menu::BattleCars::kSolo, "integra_r_98", r), battle.set_name(menu::BattleCars::kSolo, "Tres");
    battle.lap("tsukuba", 70000), battle.lap("tsukuba", 71000), battle.lap("suzuka", 130000), battle.lap("tsukuba", 69000);
    CHECK(battle.rename(0, "Cuatro"));
    menu::BattleCars again(n);
    const auto laps = again.laps("Cuatro");
    CHECK(laps.size() == 2 && laps[0].course == "tsukuba" && laps[0].ms == 69000 && laps[1].ms == 130000 && again.laps("Tres").empty());
    CHECK(again.mine().size() == 4 && again.forget(0) && again.laps("Cuatro").empty());
}
