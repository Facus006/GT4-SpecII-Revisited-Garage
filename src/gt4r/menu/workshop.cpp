#include "gt4r/menu/workshop.h"

#include "gt4r/menu/game_internal.h"
#include "gt4r/menu/runtime.h"

#include "gt4r/sim/car_spec.h"
#include "gt4r/sim/showroom.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace gt4r::menu {

namespace {

constexpr u64 kNone = ~u64(0);
constexpr int kType[Workshop::kKinds] = {12, 14, 11, 10};
// An engine's own feeding: they come and go with it. (The work done on an engine, 15 .. 18, and the exhaust, 20, stay the car's.)
constexpr int kWithEngine[] = {14, 13, 19, 28};
constexpr int kSlot(int type) {
    switch (type) {
    case 10: return 0x40;
    case 11: return 0x48;
    case 12: return 0x38;
    case 13: return 0xA8;
    case 14: return 0xB0;
    case 18: return 0xA0;
    case 19: return 0xD8;
    case 28: return 0x108;
    default: return -1;
    }
}
void clear_power_limit(CarRecord& r) { // (+0x15E is a share of the engine's own output: another engine's is its own)
    for (int s = 0; s < 3; ++s) r.sheet(s)[0x15E] = r.sheet(s)[0x15F] = 0;
}

} // namespace

Workshop::Workshop(Database& d, GameState& s) : d_(d), state_(s), car_(s.garage[size_t(s.riding_car)].car), now_(record()) {
    for (int k = 0; k < kKinds; ++k) donor_[size_t(k)] = owner(Kind(k));
}

Workshop::Workshop(Database& d, GameState& s, std::string car, CarRecord* own) : d_(d), state_(s), own_(own), car_(std::move(car)), now_(*own) {
    for (int k = 0; k < kKinds; ++k) donor_[size_t(k)] = owner(Kind(k));
}

std::string Workshop::wheel_label() const {
    u64 code;
    std::memcpy(&code, now_.active() + 0xF0, 8);
    return code == kNone ? std::string() : d_.label(code);
}
std::optional<CarRecord> Workshop::as_sold(const std::string& car) {
    CarRecord r;
    return set_car(d_, r, car, 0) ? std::optional<CarRecord>(r) : std::nullopt;
}

CarRecord& Workshop::record() const { return own_ ? *own_ : *state_.garage[size_t(state_.riding_car)].record; }

u64 Workshop::part(const CarRecord& r, int type) const {
    u64 v;
    std::memcpy(&v, r.active() + kSlot(type), 8);
    return v;
}

const std::vector<std::pair<u64, int>>& Workshop::parts(const std::string& car) {
    const auto it = parts_.find(car);
    return it != parts_.end() ? it->second : parts_.emplace(car, car_part_list(d_, car)).first->second;
}

u64 Workshop::sold(const std::string& car, int type) {
    // By the car's row, as the game makes a car: 55 of Spec II's have no parts row under their own label. (The tables past 26 are by label.)
    auto it = sold_.find(car);
    if (it == sold_.end()) {
        std::array<u64, 32> all;
        all.fill(kNone);
        if (const std::optional<db::CarParts> own = db::car_parts(*d_.db, car))
            for (size_t t = 1; t <= own->parts.size(); ++t) all[t] = u64(own->parts[t - 1]);
        for (u32 t = 27; t < 32; ++t)
            if (const std::optional<u32> row = d_.db->default_part(car, t)) all[t] = u64(db::part_id(t, *row));
        it = sold_.emplace(car, all).first;
    }
    return type >= 0 && size_t(type) < it->second.size() ? it->second[size_t(type)] : kNone;
}

// Whose part the car has: its own, else the first car sold with it or that a shop sells it for.
std::string Workshop::owner(Kind k) {
    const int type = kType[k];
    const u64 code = part(now_, type);
    if (code == kNone || sold(car_, type) == code) return car_;
    for (const auto& [c, cat] : parts(car_))
        if (c == code) return car_;
    for (const db::CarEntry& c : d_.cars)
        if (sold(c.label, type) == code) return c.label;
    for (const db::CarEntry& c : d_.cars)
        for (const auto& [p, cat] : parts(c.label))
            if (p == code) return c.label;
    return car_;
}

const std::vector<Workshop::Option>& Workshop::options(Kind k) {
    std::vector<Option>& out = options_[k];
    if (!out.empty()) return out;
    const int type = kType[k];
    const std::string& from = donor_[k];
    if (k == Engine) {
        if (const u64 e = sold(from, type); e != kNone) out.push_back({e, 0});
        return out;
    }
    for (const auto& [code, cat] : parts(from)) {
        if (code == kNone || int(code >> 32) != type) continue;
        if (type == 11) { // (a stepless or motor gearbox has no fixed gears to move to another car)
            const ByteSpan row = db::part_row(*d_.db, db::PartId(code));
            if (from != car_ && (row.size() < 0x2A || row[0x23] || row[0x25])) continue;
        }
        if (std::none_of(out.begin(), out.end(), [&](const Option& o) { return o.code == code; })) out.push_back({code, cat});
    }
    if (const u64 own = sold(from, type); own != kNone && std::none_of(out.begin(), out.end(), [&](const Option& o) { return o.code == own; }))
        out.insert(out.begin(), Option{own, 0});
    std::stable_sort(out.begin(), out.end(), [](const Option& a, const Option& b) { return a.category < b.category; });
    return out;
}

bool Workshop::gives(Kind k, const std::string& car) {
    auto& kept = gives_.try_emplace(car, std::array<signed char, kKinds>{-1, -1, -1, -1}).first->second[k];
    if (kept >= 0) return kept != 0;
    bool yes = false;
    const u64 code = d_.code(0, car);
    if (car != car_ && code != kNone && d_.db->mod_car_file(code)) yes = false; // (a mod car's rows go with its mod)
    else if (k == Engine) {
        const u64 e = sold(car, 12);
        const std::optional<db::Engine> row = e == kNone ? std::nullopt : db::Engine::read(db::part_row(*d_.db, db::PartId(e)));
        yes = row && row->points > 1 && row->torque[size_t(row->points / 2)] > 0;
    } else {
        const std::string was = std::exchange(donor_[k], car);
        const std::vector<Option> list = std::exchange(options_[k], {});
        const std::vector<Option>& now = options(k);
        yes = k == Turbo ? std::any_of(now.begin(), now.end(), [](const Option& o) { return o.category > 0; }) : !now.empty();
        donor_[k] = was, options_[k] = list;
    }
    kept = yes;
    return yes;
}

void Workshop::take(Kind k, const std::string& car) {
    donor_[k] = car, options_[k].clear();
    const std::vector<Option>& list = options(k);
    if (list.empty()) return;
    size_t pick = 0;
    const u64 own = sold(car, kType[k]);
    for (size_t i = 0; i < list.size(); ++i)
        if (k == Turbo ? list[i].category < 5 : list[i].code == own) pick = i;
    choose(k, int(pick));
}

int Workshop::chosen(Kind k) {
    const u64 code = part(now_, kType[k]);
    const std::vector<Option>& list = options(k);
    for (size_t i = 0; i < list.size(); ++i)
        if (list[i].code == code) return int(i);
    return -1;
}

void Workshop::choose(Kind k, int option) {
    const std::vector<Option>& list = options(k);
    if (option < 0 || size_t(option) >= list.size()) return;
    const Option o = list[size_t(option)];
    if (k == Engine) {
        if (part(now_, 12) == o.code) return;
        fit_part(d_, now_, 12, o.code, -1);
        clear_power_limit(now_);
        sim::EngineTune own = tune();
        own.rev_100 = 0, own.launch_100 = 0, set_tune(own); // (the limit is the engine's; the limiter's manners are the car's)
        for (int t : kWithEngine) fit_part(d_, now_, t, sold(donor_[Engine], t), -1);
        donor_[Turbo] = donor_[Engine], options_[Turbo].clear();
        return;
    }
    fit_part(d_, now_, kType[k], o.code, o.category);
    if (k == Turbo && o.category > 0) // (as the tune shops: a turbine kit in place of the tuned head and the compressor)
        for (int t : {13, 28}) fit_part(d_, now_, t, kNone, -1);
}

void Workshop::stock() {
    for (int k = 0; k < kKinds; ++k) donor_[size_t(k)] = car_, options_[size_t(k)].clear();
    fit_part(d_, now_, 12, sold(car_, 12), -1);
    clear_power_limit(now_);
    set_tune({});
    for (int t : kWithEngine) fit_part(d_, now_, t, sold(car_, t), -1);
    for (int t : {10, 11}) fit_part(d_, now_, t, sold(car_, t), -1);
}

int Workshop::drive_layout() {
    const u64 code = part(now_, 10);
    const ByteSpan row = code == kNone ? ByteSpan{} : db::part_row(*d_.db, db::PartId(code));
    return row.size() > 0x10 ? int(row[0x10]) : -1;
}

bool Workshop::changed() const {
    const CarRecord& r = record();
    for (int t : {10, 11, 12, 13, 14, 18, 19, 28})
        if (part(r, t) != part(now_, t)) return true;
    return !(sim::OwnSetup::read(r.active()).tune == tune()) || std::memcmp(r.active() + 0x15E, now_.active() + 0x15E, 2) != 0;
}

void Workshop::set_tune(const sim::EngineTune& t) {
    for (int s = 0; s < 3; ++s) {
        sim::OwnSetup o = sim::OwnSetup::read(now_.sheet(s));
        o.tune = t, o.write(now_.sheet(s));
    }
}

int Workshop::own_rev_limit() {
    sim::Equipment eq;
    std::memcpy(eq.bytes.data(), now_.active(), sim::Equipment::kSize);
    sim::OwnSetup o = sim::OwnSetup::read(eq.bytes.data());
    o.tune.rev_100 = 0, o.write(eq.bytes.data());
    sim::Spec spec;
    sim::build_spec(*d_.db, d_.program, eq, 0, spec);
    return std::max(sim::spec_figures(spec).rev_limit_rpm, int(spec.b(0xBE)) * 100 + 200);
}
void Workshop::set_rev_limit(int rpm) {
    sim::EngineTune t = tune();
    t.rev_100 = rpm == own_rev_limit() ? u8(0) : u8(std::clamp(rpm / 100, 10, 250));
    set_tune(t);
    if (launch() > rev_limit()) set_launch(rev_limit());
}
void Workshop::set_drop(int rpm) {
    sim::EngineTune t = tune();
    t.drop_50 = rpm == sim::EngineTune::kGameDrop ? u8(0) : u8(std::clamp(rpm / 50, 1, 31));
    set_tune(t);
}
void Workshop::set_bangs(int kind) {
    sim::EngineTune t = tune();
    t.bangs = u8(std::clamp(kind, 0, 2)), set_tune(t);
}
void Workshop::set_shift_bang(bool on) {
    sim::EngineTune t = tune();
    t.shift_bang = on, set_tune(t);
}
Workshop::Ecu Workshop::ecu() {
    if (part(now_, 18) != kNone) return Ecu::Fitted;
    for (const auto& [code, kind] : parts(car_))
        if (code != kNone && int(code >> 32) == 18) return own_ ? Ecu::Fitted : Ecu::ForSale;
    return Ecu::None;
}
void Workshop::set_launch(int rpm) {
    if (own_ && rpm >= kLeastLaunch && part(now_, 18) == kNone)
        for (const auto& [code, kind] : parts(car_))
            if (code != kNone && int(code >> 32) == 18) {
                fit_part(d_, now_, 18, code, kind);
                break;
            }
    sim::EngineTune t = tune();
    t.launch_100 = rpm < kLeastLaunch ? u8(0) : u8(std::min(rpm, rev_limit()) / 100), set_tune(t);
}
int Workshop::engine_output() const {
    const u64 e = part(now_, 12);
    const ByteSpan row = e == kNone ? ByteSpan{} : db::part_row(*d_.db, db::PartId(e));
    return row.size() > 0x6F && row[0x6F] ? int(row[0x6F]) * 10 : 1000;
}
int Workshop::power() const {
    u16 v;
    std::memcpy(&v, now_.active() + 0x15E, 2);
    return v ? int(std::lround(float(v) * 100 / float(engine_output()))) : 100;
}
void Workshop::set_power(int percent) {
    const u16 v = percent == 100 ? u16(0) : u16(std::clamp(engine_output() * percent / 100, 1, 65535));
    for (int s = 0; s < 3; ++s) std::memcpy(now_.sheet(s) + 0x15E, &v, 2);
}
int Workshop::turbo_stage() {
    const u64 kit = part(now_, 14);
    const ByteSpan row = kit == kNone ? ByteSpan{} : db::part_row(*d_.db, db::PartId(kit));
    return row.size() > 8 && row[8] >= 1 && row[8] <= 4 ? int(row[8]) : 0;
}

int Workshop::price() {
    if (own_) return 0;
    const CarRecord& r = record();
    int total = 0;
    const auto pay = [&](int type, int least) {
        const u64 code = part(now_, type);
        if (code == kNone || code == part(r, type) || code == sold(car_, type)) return;
        total += std::max(least, part_shop_price(d_, type, code));
    };
    if (const u64 e = part(now_, 12); e != kNone && e != part(r, 12) && e != sold(car_, 12)) {
        const std::optional<db::Engine> row = db::Engine::read(db::part_row(*d_.db, db::PartId(e)));
        total += std::max(10000, (row ? int(row->catalog_ps) : 0) * 100);
    }
    if (part(now_, 14) != sold(donor_[Engine], 14) || part(now_, 12) == part(r, 12)) pay(14, 5000); // (an engine's own comes with it)
    pay(11, 5000), pay(10, 10000);
    // The engine's work: its output by how much more it makes than it did, the rest of the tune at one price.
    u16 before = 0;
    std::memcpy(&before, r.active() + 0x15E, 2);
    if (const int out = engine_output(), was = part(r, 12) == part(now_, 12) && before ? before * 100 / out : 100; power() > was) total += (power() - was) * 200;
    if (const sim::EngineTune t = tune(); !(t == sim::EngineTune{}) && !(t == sim::OwnSetup::read(r.active()).tune)) total += 2500;
    return total;
}

Workshop::Figures Workshop::figures(const CarRecord& r) {
    s32 p = 0, t = 0, w = 0;
    car_figures(d_, r, p, t, w);
    return {float(p) / 100, float(t) / 100, w};
}
Workshop::Curve Workshop::curve(const CarRecord& r) {
    Curve c;
    const sim::Showroom* sr = d_.showroom();
    if (!sr) return c;
    sim::Equipment eq;
    std::memcpy(eq.bytes.data(), r.active(), sim::Equipment::kSize);
    const std::optional<sim::Charts> f = sr->charts(eq, sim::engine_condition(d_.program, sim::F(r.condition(1)), sim::F(r.condition(2)), r.no_wear()));
    if (!f) return c;
    for (size_t i = 0; i < f->engine.rpm.size(); ++i)
        c.rpm.push_back(float(f->engine.rpm[i])), c.ps.push_back(f->engine.point_ps[i].host()), c.kgfm.push_back(f->engine.point_kgfm[i].host());
    c.rev_limit = f->engine.rev_limit;
    return c;
}
Workshop::Curve Workshop::curve_before() { return curve(record()); }
Workshop::Curve Workshop::curve_after() { return curve(now_); }
Workshop::Figures Workshop::before() { return figures(record()); }
Workshop::Figures Workshop::after() { return figures(now_); }

bool Workshop::buy() {
    const int cost = price();
    if (!own_ && state_.money < cost) return false;
    state_.money -= cost;
    record() = now_;
    if (own_) return true;
    entry_from_record(d_, state_.garage[size_t(state_.riding_car)]);
    return true;
}

std::string Workshop::power_text(float ps) const {
    const GameState::Unit u = state_.power_unit();
    return std::to_string(int(std::lround(ps * u.factor))) + " " + u.name;
}

} // namespace gt4r::menu
