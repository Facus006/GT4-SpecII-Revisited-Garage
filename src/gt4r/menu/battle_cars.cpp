#include "gt4r/menu/battle_cars.h"

#include "base/file.h"
#include "base/log.h"
#include "gt4r/formats/db/car_parts.h"
#include "gt4r/menu/game_internal.h"
#include "gt4r/menu/runtime.h"
#include "gt4r/menu/workshop.h"
#include "gt4r/race/car_spec.h"
#include "gt4r/sim/equipment.h"

#include <SDL3/SDL_filesystem.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace gt4r::menu {

using script::Kind;
using script::Value;

namespace {

constexpr char kMagic[8] = {'G', 'T', '4', 'R', 'B', 'C', '0', '1'};
constexpr size_t kMostKept = 500;
constexpr int kSuspension = 3, kLightweight = 8, kWings = 21, kLastRoadTire = 10; // (11 and 12: dirt and snow, the course's to say)

sim::Equipment equipment(const CarRecord& r) {
    sim::Equipment eq;
    std::copy(r.active(), r.active() + sim::Equipment::kSize, eq.bytes.begin());
    return eq;
}
void put_text(std::vector<u8>& out, const std::string& s) {
    const u16 n = u16(std::min<size_t>(s.size(), 200));
    out.push_back(u8(n)), out.push_back(u8(n >> 8)), out.insert(out.end(), s.begin(), s.begin() + n);
}
bool take_text(ByteSpan d, size_t& at, std::string& s) {
    if (at + 2 > d.size()) return false;
    const size_t n = size_t(d[at]) | size_t(d[at + 1]) << 8;
    if (at + 2 + n > d.size()) return false;
    s.assign(reinterpret_cast<const char*>(d.data()) + at + 2, n), at += 2 + n;
    return true;
}
u32 sum_of(ByteSpan d) { // FNV-1a
    u32 h = 2166136261u;
    for (u8 b : d) h = (h ^ b) * 16777619u;
    return h;
}

} // namespace

// ---------------------------------------------------------------------------------------------
// A car being built
// ---------------------------------------------------------------------------------------------

CarBuild::CarBuild(GameNatives& n, std::string car, const CarRecord& r) : record(r), first(r), n_(n), car_(std::move(car)) {
    Database& d = n_.db();
    // The wheels' makers, by how their labels start.
    static constexpr std::pair<const char*, const char*> kBrands[] = {{"bbs_", "BBS"},     {"brdg", "Bridgestone"}, {"dnlp", "Dunlop"},     {"enke", "Enkei"},   {"flkn", "Falken"},
                                                                      {"oz__", "OZ"},      {"rays", "Rays"},        {"spln", "Speedline"},  {"ykhm", "Yokohama"}};
    brands_ = std::make_shared<std::vector<Brand>>();
    if (const db::Labels* l = d.db->labels("WHEEL"))
        for (const auto& [key, name] : kBrands) {
            Brand b{name, {}};
            for (const auto& [label, id] : l->entries)
                if (label.rfind(key, 0) == 0) b.wheels.push_back(label);
            std::sort(b.wheels.begin(), b.wheels.end());
            if (!b.wheels.empty()) brands_->push_back(std::move(b));
        }
    // The suspension kits, the one it is sold with first.
    s64 sold = db::kNoPart;
    if (const std::optional<db::CarParts> own = db::car_parts(*d.db, car_)) sold = own->part(db::PartTable::Suspension);
    if (sold != db::kNoPart) kits_.push_back({u64(sold), 0});
    for (const auto& [code, category] : car_part_list(d, car_)) {
        if (code != kNoCode && int(code >> 32) == int(db::PartTable::FrontTire) && category >= 0 && category <= kLastRoadTire && std::find(tires_.begin(), tires_.end(), category) == tires_.end())
            tires_.push_back(category);
        if (code != kNoCode && int(code >> 32) == kSuspension && std::none_of(kits_.begin(), kits_.end(), [&, c = code](const auto& k) { return k.first == c; }))
            kits_.push_back({code, category});
    }
    std::sort(tires_.begin(), tires_.end());
    for (const auto& [code, category] : car_part_list(d, car_))
        if (code != kNoCode && int(code >> 32) == kLightweight && std::none_of(light_.begin(), light_.end(), [&, c = category](const auto& k) { return k.second == c; }))
            light_.push_back({code, category});
    std::sort(light_.begin(), light_.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
    if (light_.size() > 3 && light_.front().second == 0) light_.erase(light_.begin()); // (a mod's "stage" that is the car as sold)
    const ByteSpan row = d.car_row(car_);
    const auto& all = d.spec(car_).paints;
    const size_t paints = all.size() - (all.size() > 1 && row.size() > 0x12 && (row[0x12] & 2) ? 1 : 0);
    for (size_t i = 0; i < paints; ++i) paints_.push_back({all[i].name, {all[i].chip[0], all[i].chip[1], all[i].chip[2], all[i].chip[3]}});
    if (!(row.size() > 0x16 && row[0x16])) { // (isChangeWingDisabled)
        wings_.push_back("");
        for (int i = 1; i <= kWings; ++i) { // (the wing shop's own list)
            char label[8];
            std::snprintf(label, sizeof label, "p%03d", i);
            if (d.code(kWingTable, label) != kNoCode) wings_.push_back(label);
        }
    }
    if (!kits_.empty()) std::stable_sort(kits_.begin() + (sold != db::kNoPart), kits_.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
    // The rims as sold.
    CarRecord fresh;
    if (set_car(d, fresh, car_, 0)) {
        for (int i = 0; i < 4; ++i) sold_wheel_[i] = u64(fresh.wheel(i));
        sold_wheel_[4] = fresh.u64at(0xF0);
    } else std::fill(std::begin(sold_wheel_), std::end(sold_wheel_), kNoCode);
    read();
}

void CarBuild::read() {
    const std::optional<sim::WheelSize> tires = sim::tire_row_sizes(*n_.db().db, equipment(record));
    has_sizes_ = tires && tires->axle[0].sane() && tires->axle[1].sane(); // (not the oldest four, whose tires are off the scale)
    if (tires) fit = WheelFit(*tires, sim::WheelSize::read(record.active()));
    u64 code;
    std::memcpy(&code, record.active() + 0xF0, 8);
    brand = -1, wheel = 0;
    if (code == kNoCode) return;
    const std::string label = n_.db().label(code);
    for (size_t b = 0; b < brands_->size(); ++b)
        for (size_t w = 0; w < (*brands_)[b].wheels.size(); ++w)
            if ((*brands_)[b].wheels[w] == label) brand = int(b), wheel = int(w);
}

int CarBuild::paint() const { return s8(record.active()[0x18]); }

const CarBuild::Figures& CarBuild::figures() {
    if (!figured_once_ || figured_.bytes != record.bytes) {
        s32 p = 0, t = 0, w = 0;
        car_figures(n_.db(), record, p, t, w);
        figures_ = {float(p) / 100, float(t) / 100, w}, figured_ = record, figured_once_ = true;
    }
    return figures_;
}

std::shared_ptr<Workshop> CarBuild::workshop() { return std::make_shared<Workshop>(n_.db(), n_.state(), car_, &record); }

WheelPage CarBuild::wheel_page() {
    read(); // (the record may have been put back since)
    WheelPage p;
    p.free = true, p.fit = fit, p.fit.was = fit.now;
    for (const Brand& b : *brands_) p.tabs.push_back({b.name, b.wheels});
    const db::CarEntry* entry = n_.db().car(car_);
    p.fitted = wheel_label(), p.shown = p.fitted.empty() && entry ? entry->model : p.fitted;
    if (brand >= 0) p.tab = brand;
    p.wheelbase = race::read_car_spec(*n_.db().db, car_).wheelbase;
    if (const auto box = race::car_box(*n_.db().db, car_)) p.stand.box = *box;
    return p;
}
void CarBuild::put(const WheelPage& p) {
    fit = p.fit;
    step_size(WheelFit::Width, 0, 0);
    if (p.wheel >= 0) set_wheel(p.tab, p.wheel);
}
HeightPage CarBuild::height_page() {
    HeightPage p;
    if (const auto box = race::car_box(*n_.db().db, car_)) p.stand.box = *box;
    const bool es = n_.rt.language() == "ES";
    for (int i = 0; i < suspensions(); ++i) p.kits.push_back(i ? (es ? "Etapa " : "Stage ") + std::to_string(i) : es ? "De serie" : "Stock");
    p.kit = std::max(suspension(), 0);
    const ByteSpan row = db::part_row(*n_.db().db, equipment(record).part(sim::Equipment::Suspension));
    for (size_t a = 0; a < 2; ++a) {
        p.sold[a] = row.size() >= 0xC ? int(rd16(row, 6 * a + 4)) : 0;
        if (height_can_set()) p.lo[a] = kLowestRide, p.hi[a] = kHighestRide;
        p.now[a] = p.was[a] = height(int(a));
    }
    p.row = height_can_set() || p.kits.size() < 2 ? 0 : -1;
    return p;
}
void CarBuild::put(const HeightPage& p) {
    set_suspension(p.kit);
    set_height(0, p.now[0]), set_height(1, p.now[1]);
}

void CarBuild::step_size(WheelFit::What what, int axle, int by) {
    if (!has_sizes_ || (by && !fit.step(what, axle, by))) return; // (by 0: as chosen elsewhere)
    const auto own = fit.own();
    for (int i = 0; i < 3; ++i) {
        if (own) own->write(record.sheet(i));
        else sim::WheelSize::clear(record.sheet(i));
    }
}

void CarBuild::set_wheel(int b, int w) {
    brand = std::clamp(b, -1, int(brands_->size()) - 1);
    const int n = brand < 0 ? 1 : int((*brands_)[size_t(brand)].wheels.size());
    wheel = std::clamp(w, 0, n - 1);
    const u64 code = brand < 0 ? kNoCode : n_.db().code(kWheelTable, (*brands_)[size_t(brand)].wheels[size_t(wheel)]);
    for (int i = 0; i < 4; ++i) record.set_wheel(i, s64(brand < 0 ? sold_wheel_[i] : code));
    const u64 fitted = brand < 0 ? sold_wheel_[4] : code;
    for (int i = 0; i < 3; ++i) std::memcpy(record.sheet(i) + 0xF0, &fitted, 8);
}

std::string CarBuild::wheel_label() const {
    u64 code;
    std::memcpy(&code, record.active() + 0xF0, 8);
    return code == kNoCode ? std::string() : n_.db().label(code);
}

void CarBuild::set_paint(int i) {
    if (i >= 0 && size_t(i) < paints_.size())
        for (int s = 0; s < 3; ++s) record.sheet(s)[0x18] = u8(i);
}
std::string CarBuild::wing() const {
    u64 code;
    std::memcpy(&code, record.active() + 0x100, 8);
    return code == kNoCode ? std::string() : n_.db().label(code);
}
void CarBuild::set_wing(const std::string& label) {
    const u64 code = label.empty() ? kNoCode : n_.db().code(kWingTable, label);
    for (int i = 0; i < 3; ++i) std::memcpy(record.sheet(i) + 0x100, &code, 8);
}
int CarBuild::weight() const {
    const u64 now = u64(equipment(record).part(sim::Equipment::Lightweight));
    for (size_t i = 0; i < light_.size(); ++i)
        if (light_[i].first == now) return int(i) + 1;
    return 0;
}
void CarBuild::set_weight(int stage) {
    if (stage < 0 || stage >= weights() || stage == weight()) return;
    fit_part(n_.db(), record, kLightweight, stage ? light_[size_t(stage - 1)].first : kNoCode, stage ? light_[size_t(stage - 1)].second : -1);
}

int CarBuild::suspension() const {
    const u64 now = u64(equipment(record).part(sim::Equipment::Suspension));
    for (size_t i = 0; i < kits_.size(); ++i)
        if (kits_[i].first == now) return int(i);
    return -1;
}
void CarBuild::set_suspension(int i) {
    if (i < 0 || size_t(i) >= kits_.size() || i == suspension()) return;
    fit_part(n_.db(), record, kSuspension, kits_[size_t(i)].first, kits_[size_t(i)].second);
}
bool CarBuild::height_can_set() const {
    const ByteSpan row = db::part_row(*n_.db().db, equipment(record).part(sim::Equipment::Suspension));
    return row.size() >= 0xC && (rd16(row, 0) < rd16(row, 2) || rd16(row, 6) < rd16(row, 8));
}
int CarBuild::height(int axle) const {
    const sim::Equipment eq = equipment(record);
    if (const int mm = eq.h(axle ? sim::Equipment::RideRear : sim::Equipment::RideFront)) return mm;
    const ByteSpan row = db::part_row(*n_.db().db, eq.part(sim::Equipment::Suspension));
    return row.size() >= 0xC ? int(rd16(row, size_t(axle) * 6 + 4)) : 0;
}
void CarBuild::set_height(int axle, int mm) {
    if (!height_can_set()) return;
    for (int i = 0; i < 3; ++i) {
        const u16 v = u16(std::clamp(mm, kLowestRide, kHighestRide));
        std::memcpy(record.sheet(i) + (axle ? sim::Equipment::RideRear : sim::Equipment::RideFront), &v, 2);
    }
}

// ---------------------------------------------------------------------------------------------
// The players' cars and the page
// ---------------------------------------------------------------------------------------------

BattleCars::BattleCars(GameNatives& n) : n_(n) {}
std::shared_ptr<BattleCars> make_battle_cars(GameNatives& n) { return std::make_shared<BattleCars>(n); }

std::string BattleCars::t(const char* es, const char* en) const { return n_.rt.language() == "ES" ? es : en; }

Value BattleCars::object(int player) const {
    const Value game = n_.rt.vm().lookup("main::game");
    return game.p ? n_.rt.vm().attribute(game, player ? "car_garage_2p" : "car_garage") : Value{};
}
void BattleCars::set_object(int player, Value v) {
    if (n_.game) n_.game->set(player ? "car_garage_2p" : "car_garage", std::move(v));
}

std::unique_ptr<CarBuild> BattleCars::build(const std::string& car, const CarRecord& record) {
    if (!n_.db().db || !n_.db().car(car)) return nullptr;
    return std::make_unique<CarBuild>(n_, car, record);
}
std::unique_ptr<CarBuild> BattleCars::build(int player) {
    const Player& p = player_[size_t(std::clamp(player, 0, kWho - 1))];
    return p.car ? build(p.car->label, p.car->own) : nullptr;
}

void BattleCars::use(int player, const std::string& car, const CarRecord& record) {
    auto c = std::make_shared<CarHandle>();
    c->state = &n_.state(), c->label = car, c->own = record;
    player_[size_t(std::clamp(player, 0, kWho - 1))].car = c;
    if (player > 1) return;
    set_object(player & 1, make_car_value(n_, c));
    // The page shown afresh, as when it opens.
    if (const auto page = page_.lock(); page && n_.rt.current_page() == page.get())
        if (const auto it = page->members.find("onInitialize"); it != page->members.end())
            n_.rt.queue_function(it->second->value, {n_.rt.context()}, "2 Player Battle: the car built");
}

BattleDrive BattleCars::drive(int player) const {
    if (player > 1) return player_[size_t(player)].drive;
    const RaceRequest& q = n_.state().race;
    const bool two = player != 0;
    BattleDrive d;
    d.manual = (two ? q.manual_2p : q.manual) != 0;
    d.aids = (two ? q.assist_asm_2p : q.assist_asm) ? 2 : (two ? q.assist_tcs_2p : q.assist_tcs) ? 1 : 0;
    d.tire = two ? q.tire_2p : q.tire;
    if (d.tire > kLastRoadTire) d.tire = -1;
    return d;
}
void BattleCars::set_drive(int player, const BattleDrive& d) {
    if (player > 1) return void(player_[size_t(player)].drive = d);
    RaceRequest& q = n_.state().race;
    const bool two = player != 0;
    (two ? q.manual_2p : q.manual) = d.manual, (two ? q.assist_asm_2p : q.assist_asm) = d.aids == 2, (two ? q.assist_tcs_2p : q.assist_tcs) = d.aids > 0, (two ? q.tire_2p : q.tire) = d.tire;
}

bool BattleCars::built(size_t player) {
    raced_ = true;
    player_[player & 1].drive = drive(int(player));
    CarHandle* const c = car_handle(object(int(player)));
    return c && c == player_[player & 1].car.get();
}

// Before the page's script: after a race its project is read anew and has forgotten the garage's cars; ours are put back.
void BattleCars::entering() {
    if (!std::exchange(raced_, false)) return;
    for (int i = 0; i < 2; ++i)
        if (!object(i).p && player_[size_t(i)].car) set_object(i, make_car_value(n_, player_[size_t(i)].car)), set_drive(i, player_[size_t(i)].drive);
}

void BattleCars::took_page() {
    const Value game = n_.rt.vm().lookup("main::game");
    if (!game.p || !n_.db().db) return;
    for (int i = 0; i < 2; ++i) {
        Player& p = player_[size_t(i)];
        CarHandle* const c = car_handle(object(i));
        if (c && c == p.car.get()) continue;
        std::string car;
        CarRecord record;
        const bool garage = c != nullptr;
        if (c && !c->label.empty()) car = c->label, record = c->record();
        else if (!c) {
            car = n_.rt.vm().attribute(game, i ? "car_code_2p" : "car_code").to_string();
            const Value color = n_.rt.vm().attribute(game, i ? "car_color_2p" : "car_color");
            if (!car.empty() && !set_car(n_.db(), record, car, color.is_number() ? int(color.as_float()) : 0)) car.clear();
        }
        p.car.reset(), name_[size_t(i)].clear();
        if (car.empty()) continue;
        // A new one: ours from now on, built before anything else.
        p.car = std::make_shared<CarHandle>();
        p.car->state = &n_.state(), p.car->label = car, p.car->own = record;
        set_object(i, make_car_value(n_, p.car));
        // (a garage car comes with its own tires and its settings' aids: the page asks for neither)
        if (BattleDrive d = drive(i); garage) d.tire = -1, d.aids = 2, set_drive(i, d);
        else set_drive(i, d);
        ask(Ask::Build, i);
    }
    words();
}

// The page's own words for the cars as built, and which of our buttons are there.
void BattleCars::words() {
    const auto page = page_.lock();
    if (!page) return;
    const auto say = [](const std::shared_ptr<LiveWidget>& w, const std::string& s) {
        if (!w) return;
        auto& p = w->data.properties;
        p.erase(std::remove_if(p.begin(), p.end(), [](const Property& q) { return q.name == "key" || q.name == "key_page"; }), p.end());
        w->set_property("text", Value::string(s));
    };
    for (int i = 0; i < 2; ++i) {
        const auto pane = page->child(i ? "P2" : "P1");
        if (!pane) continue;
        const Player& p = player_[size_t(i)];
        if (const auto b = pane->child("OwnBuild")) b->set_property("visible", Value::integer(p.car != nullptr)), b->set_property("can_focus", Value::integer(p.car != nullptr));
        const auto info = pane->child("Info");
        if (!p.car || !info) continue;
        s32 power = 0, torque = 0, weight = 0;
        car_figures(n_.db(), p.car->own, power, torque, weight);
        const GameState::Unit tu = n_.state().torque_unit();
        char b[64];
        std::snprintf(b, sizeof b, "%.1f", double(float(torque) / 100 * tu.factor));
        const auto label = [&](const char* row) { const auto w = info->child(row); return w ? w->child("label") : nullptr; };
        say(label("Power"), t("Potencia: ", "Power: ") + power_text(float(power) / 100) + "   " + std::to_string(weight) + " kg");
        say(label("Torque"), t("Par de torsi\xC3\xB3n: ", "Torque: ") + b + " " + tu.name);
    }
}

bool BattleCars::key(Key k) {
    if (k != Key::Up && k != Key::Down && k != Key::Left && k != Key::Right) return false;
    const auto page = page_.lock();
    if (!page || n_.rt.current_page() != page.get()) return false;
    struct Place {
        std::shared_ptr<LiveWidget> w;
        float x;
    };
    const auto one = page->child("P1"), two = page->child("P2");
    const auto choose = [](const std::shared_ptr<LiveWidget>& pane) { const auto b = pane ? pane->child("Buttons") : nullptr; return b ? b->child("Select") : nullptr; };
    std::vector<std::vector<Place>> rows{{{one->child("OwnMine"), 88}, {one->child("OwnBuild"), 232}, {two->child("OwnMine"), 408}, {two->child("OwnBuild"), 552}},
                                         {{choose(one), 160}, {page->child("RaceStart"), 320}, {choose(two), 480}}};
    for (auto& row : rows) std::erase_if(row, [](const Place& p) { return !p.w || !p.w->visible(); });
    const auto now = page->focus.lock();
    for (size_t r = 0; r < rows.size(); ++r)
        for (size_t i = 0; i < rows[r].size(); ++i) {
            if (rows[r][i].w != now) continue;
            std::shared_ptr<LiveWidget> to;
            if (k == Key::Left || k == Key::Right) {
                if (k == Key::Left ? i > 0 : i + 1 < rows[r].size()) to = rows[r][k == Key::Left ? i - 1 : i + 1].w;
            } else if (k == Key::Up ? r > 0 : r + 1 < rows.size()) {
                float least = 1e9f;
                for (const Place& p : rows[k == Key::Up ? r - 1 : r + 1])
                    if (const float d = std::fabs(p.x - rows[r][i].x); d < least) least = d, to = p.w;
            }
            if (!to) return true;
            const Value play = n_.rt.vm().attribute(n_.rt.vm().lookup("main::sound"), "play");
            if (play.p) n_.rt.vm().call(play, std::vector<Value>{Value::string("cursor")});
            n_.rt.set_focus(*page, to);
            return true;
        }
    return false;
}

static bool one_has(const std::shared_ptr<LiveWidget>& page) {
    const auto one = page->child("P1");
    return one && one->child("OwnMine");
}

void BattleCars::sound(const char* name) {
    const Value play = n_.rt.vm().attribute(n_.rt.vm().lookup("main::sound"), "play");
    if (play.p) n_.rt.vm().call(play, std::vector<Value>{Value::string(name)});
}

void BattleCars::add_to_page() {
    Runtime& rt = n_.rt;
    if (rt.is_prologue() || !n_.db().db) return;
    const std::shared_ptr<LiveWidget> page = rt.vm().lookup("ArcadeProject::SplitRoot").as<LiveWidget>();
    if (!page || one_has(page) || page->members.find("onInitialize") == page->members.end()) return;
    const auto start = page->child("RaceStart");
    const auto one = page->child("P1"), two = page->child("P2");
    const auto buttons = one ? one->child("Buttons") : nullptr;
    const auto model = buttons ? buttons->child("Select") : nullptr;
    if (!start || !one || !two || !model || start->members.find("onActivate") == start->members.end()) return;
    page_ = page;
    if (!loaded_) load();
    const auto sound = [&rt](const char* name) {
        const Value play = rt.vm().attribute(rt.vm().lookup("main::sound"), "play");
        if (play.p) rt.vm().call(play, std::vector<Value>{Value::string(name)});
    };
    const auto add = [&](const std::shared_ptr<LiveWidget>& to, const char* name, float x, float y, float w, const std::string& words, const std::string& tip, std::function<void()> press) {
        constexpr float kH = 32;
        const std::shared_ptr<LiveWidget> b = model->copy();
        b->rename(name);
        const auto place = [](LiveWidget& at, float px, float py, float pw, float ph) {
            at.set_property("x", Value::number(px)), at.set_property("y", Value::number(py)), at.set_property("w", Value::number(pw)), at.set_property("h", Value::number(ph));
        };
        place(*b, x, y, w, kH);
        for (const auto& c : b->children) {
            place(*c, 0, c->name == "label" ? 1.0f : 0.0f, w, kH);
            c->set_property("pack_pw", Value::number(w)), c->set_property("pack_ph", Value::number(kH));
        }
        if (const auto label = b->child("label")) {
            auto& p = label->data.properties;
            p.erase(std::remove_if(p.begin(), p.end(), [](const Property& q) { return q.name == "key" || q.name == "key_page"; }), p.end());
            label->set_property("text", Value::string(words));
        }
        b->set_property("tooltip_key", Value::string(std::string(kOwnHelp) + tip));
        to->append(b);
        b->define("onActivate", script::Vm::native("onActivate", [press, sound](script::Vm&, const Value&, script::Args) {
            sound("ok");
            press();
            return Value::integer(2);
        }));
    };
    BattleCars* me = this; // (the runtime's, which outlives its pages)
    for (int i = 0; i < 2; ++i) {
        const auto& pane = i ? two : one;
        add(pane, "OwnMine", 22, 258, 132, t("Mis autos", "My cars"), t("Usar un auto que guardaste ya preparado.", "Take a car you built and kept."), [me, i] { me->ask(Ask::Mine, i); });
        add(pane, "OwnBuild", 166, 258, 132, t("Preparar", "Build"), t("Motor, turbo, caja, ruedas y altura de este auto, gratis.", "This car's engine, turbo, gearbox, wheels and ride height, for free."),
            [me, i] { me->ask(Ask::Build, i); });
    }
    const Value enter = page->members.at("onInitialize")->value;
    page->define("onInitialize", script::Vm::native("onInitialize", [me, enter](script::Vm& vm, const Value&, script::Args args) {
        me->entering();
        vm.then_call(enter, std::vector<Value>(args.begin(), args.end()), [me](script::Vm&, const Value& v) {
            me->took_page();
            return v;
        });
        return Value{};
    }));
}

// ---------------------------------------------------------------------------------------------
// My cars
// ---------------------------------------------------------------------------------------------

std::string BattleCars::power_text(float ps) const {
    const GameState::Unit u = n_.state().power_unit();
    return std::to_string(int(std::lround(ps * u.factor))) + " " + u.name;
}

std::string BattleCars::wheel_label(const CarRecord& r) const {
    u64 code;
    std::memcpy(&code, r.active() + 0xF0, 8);
    return code == kNoCode ? std::string() : n_.db().label(code);
}
std::string BattleCars::tag() const { return n_.config.region + "|" + n_.config.product + (n_.config.specii ? "|specii" : ""); }

const std::vector<BattleCars::Kept>& BattleCars::mine() {
    if (!loaded_) load();
    for (Kept& k : kept_) {
        k.here = n_.db().db && n_.db().car(k.car);
        if (!k.here || k.ps > 0) continue;
        s32 p = 0, tq = 0, w = 0;
        car_figures(n_.db(), k.record, p, tq, w), k.ps = float(p) / 100;
    }
    return kept_;
}

// The file: the magic, 0, how many, then each: its size, the disc's tag, the name, the car, the record, how it is driven; a sum at the end.
void BattleCars::load() {
    loaded_ = true;
    if (n_.config.data_dir.empty()) return;
    const std::string path = n_.config.data_dir + "/battle_cars.dat";
    std::optional<Bytes> file = gt3r::read_host_file(path);
    if (!file) return;
    const ByteSpan d(*file);
    const auto word = [&](size_t at) { return u32(d[at]) | u32(d[at + 1]) << 8 | u32(d[at + 2]) << 16 | u32(d[at + 3]) << 24; };
    if (d.size() < 20 || std::memcmp(d.data(), kMagic, 8) != 0 || word(d.size() - 4) != sum_of(d.first(d.size() - 4))) {
        // (not one of ours or damaged: put aside, never written over)
        LOG_WARN("My cars: %s cannot be read; it is kept as battle_cars.bad", path.c_str());
        SDL_RenamePath(path.c_str(), (n_.config.data_dir + "/battle_cars.bad").c_str());
        return;
    }
    size_t at = 16;
    for (u32 n = word(12); n && at + 4 <= d.size() - 4; --n) {
        const size_t size = word(at);
        at += 4;
        if (size > d.size() - 4 - at) break;
        const ByteSpan one = d.subspan(at, size);
        at += size;
        size_t in = 0;
        std::string its;
        Kept k;
        if (take_text(one, in, its) && its == tag() && take_text(one, in, k.name) && take_text(one, in, k.car) && one.size() - in == CarRecord::kSize + 3) {
            std::copy_n(one.begin() + s64(in), CarRecord::kSize, k.record.bytes.begin());
            const u8* const how = one.data() + in + CarRecord::kSize;
            k.drive = {how[0] != 0, std::clamp(int(how[1]), 0, 2), std::clamp(int(s8(how[2])), -1, kLastRoadTire)};
            kept_.push_back(std::move(k));
        } else others_.emplace_back(one.begin(), one.end());
    }
}

bool BattleCars::save() {
    if (n_.config.data_dir.empty()) return false;
    std::vector<u8> out(kMagic, kMagic + 8);
    const auto word = [&](u32 v) { out.push_back(u8(v)), out.push_back(u8(v >> 8)), out.push_back(u8(v >> 16)), out.push_back(u8(v >> 24)); };
    word(0), word(u32(kept_.size() + others_.size()));
    for (const Kept& k : kept_) {
        std::vector<u8> one;
        put_text(one, tag()), put_text(one, k.name), put_text(one, k.car);
        one.insert(one.end(), k.record.bytes.begin(), k.record.bytes.end());
        one.push_back(k.drive.manual), one.push_back(u8(k.drive.aids)), one.push_back(u8(k.drive.tire));
        word(u32(one.size())), out.insert(out.end(), one.begin(), one.end());
    }
    for (const std::vector<u8>& one : others_) word(u32(one.size())), out.insert(out.end(), one.begin(), one.end());
    word(sum_of(ByteSpan(out)));
    // (a new file whole before it takes the old one's place)
    const std::string path = n_.config.data_dir + "/battle_cars.dat", fresh = path + ".new";
    if (gt3r::write_host_file(fresh, ByteSpan(out)) && SDL_RenamePath(fresh.c_str(), path.c_str())) return true;
    LOG_WARN("My cars: %s cannot be written", path.c_str());
    return false;
}

bool BattleCars::keep(const std::string& name, const std::string& car, const CarRecord& record, const BattleDrive& drive) {
    if (!loaded_) load();
    const std::vector<Kept> before = kept_;
    const auto it = std::find_if(kept_.begin(), kept_.end(), [&](const Kept& k) { return k.name == name; });
    if (it != kept_.end()) *it = Kept{name, car, record, drive};
    else if (kept_.size() < kMostKept) kept_.push_back(Kept{name, car, record, drive});
    else return false;
    if (save()) return true;
    kept_ = before;
    return false;
}
bool BattleCars::forget(size_t i) {
    if (i >= kept_.size()) return false;
    const std::vector<Kept> before = kept_;
    const std::string name = kept_[i].name;
    kept_.erase(kept_.begin() + s64(i));
    if (!save()) return kept_ = before, false;
    load_laps();
    if (std::erase_if(laps_, [&](const Lap& l) { return l.name == name; })) save_laps();
    return true;
}
int BattleCars::find(const std::string& name) {
    const auto& all = mine();
    const auto it = std::find_if(all.begin(), all.end(), [&](const Kept& k) { return k.name == name; });
    return it == all.end() ? -1 : int(it - all.begin());
}
bool BattleCars::rename(size_t i, const std::string& name) {
    if (i >= kept_.size() || name.empty()) return false;
    const std::string was = kept_[i].name;
    if (was == name) return true;
    if (find(name) >= 0) return false;
    kept_[i].name = name;
    if (!save()) return kept_[i].name = was, false;
    load_laps();
    for (Lap& l : laps_)
        if (l.name == was) l.name = name;
    save_laps();
    return true;
}
int BattleCars::duplicate(size_t i) {
    if (i >= kept_.size() || kept_.size() >= kMostKept) return -1;
    Kept k = kept_[i];
    // ("Name 2", or the next number free)
    std::string stem = k.name;
    if (const size_t cut = stem.find_last_of(' '); cut != std::string::npos && cut + 1 < stem.size() && stem.find_first_not_of("0123456789", cut + 1) == std::string::npos && stem.size() - cut < 4) stem.resize(cut);
    for (int n = 2; find(k.name) >= 0; ++n) k.name = stem + " " + std::to_string(n);
    kept_.insert(kept_.begin() + s64(i) + 1, k);
    if (save()) return int(i) + 1;
    kept_.erase(kept_.begin() + s64(i) + 1);
    return -1;
}

} // namespace gt4r::menu
