#include "gt4r/menu/auto_shop.h"

#include "gt4r/menu/auto_art.h"
#include "gt4r/menu/auto_pages.h"
#include "gt4r/menu/auto_panel.h"
#include "gt4r/menu/faces_car.h"
#include "gt4r/menu/game_internal.h"
#include "gt4r/menu/runtime.h"
#include "gt4r/menu/wheel_size_shop.h"
#include "gt4r/race/car_spec.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace gt4r::menu {

using script::Kind;
using script::Value;

namespace {

class AutoShop : public AutoPanel, public std::enable_shared_from_this<AutoShop> {
public:
    explicit AutoShop(GameNatives& n) : n_(n), rt_(n.rt) {}

    void install();
    bool key(Key k);
    void step();
    bool shown() const { return open_ && rt_.current_page() && rt_.current_page() == page_.lock().get(); }

private:
    enum class Mode { Wheels, Height };

    std::string t(const char* es, const char* en) const { return rt_.language() == "ES" ? es : en; }
    CarRecord* record() {
        GameState& s = n_.state();
        if (s.riding_car < 0 || size_t(s.riding_car) >= s.garage.size() || !s.garage[size_t(s.riding_car)].used || !s.garage[size_t(s.riding_car)].record) return nullptr;
        return &*s.garage[size_t(s.riding_car)].record;
    }
    static sim::Equipment equipment(const CarRecord& r) {
        sim::Equipment eq;
        std::copy(r.active(), r.active() + sim::Equipment::kSize, eq.bytes.begin());
        return eq;
    }
    void sound(const char* name) {
        const Value play = rt_.vm().attribute(rt_.vm().lookup("main::sound"), "play");
        if (play.p) rt_.vm().call(play, std::vector<Value>{Value::string(name)});
    }
    Value car_call(const char* method, std::vector<Value> args) {
        script::Vm& vm = rt_.vm();
        const Value f = vm.attribute(vm.attribute(vm.attribute(vm.lookup("main::game"), "garage"), "riding_car"), method);
        return f.p ? vm.call(f, args) : Value{};
    }

    // --- GT Auto's first page
    void add_button(const std::shared_ptr<LiveWidget>& page, const char* name, const char* art, const Rect& box, float label_x, float label_y, float size, float art_x, float art_y,
                    const std::string& label, const std::string& help, std::function<void(script::Vm&)> press);
    struct Range {
        int lo[2] = {}, hi[2] = {}, sold[2] = {};
        bool can_set() const { return lo[0] < hi[0]; }
    };
    std::optional<Range> range();

    // --- the page
    void open();
    void close();
    void read_wheels();
    void read_fitted(const CarRecord& r, const std::string& car);
    std::shared_ptr<LiveWidget> face();
    void help(const std::string& text);
    void refresh_money();
    void show(); // the panel and the car as chosen now
    void buy_wheels();
    void save_height();
    int price() const { return wheels_.fit.changes() * 500 + (wheels_.wheel >= 0 ? wheels_.tabs[size_t(wheels_.tab)].price : 0); }

    GameNatives& n_;
    Runtime& rt_;
    std::weak_ptr<LiveWidget> page_;
    Mode mode_ = Mode::Wheels;
    bool open_ = false;
    u64 last_key_ = 0;
    int held_ = 0; // pictures of keys in a row: a key held moves faster

    WheelPage wheels_;
    HeightPage height_;
    std::string category_;
    bool done_ = false; // the last key bought or saved: said in the line of help
};

// ---------------------------------------------------------------------------------------------
// The buttons and the page's hooks
// ---------------------------------------------------------------------------------------------

void AutoShop::add_button(const std::shared_ptr<LiveWidget>& page, const char* name, const char* picture, const Rect& box, float label_x, float label_y, float size, float art_x,
                          float art_y, const std::string& words, const std::string& tip, std::function<void(script::Vm&)> press) {
    const std::shared_ptr<LiveWidget> model = page->child("Oil");
    if (!model) return;
    const auto place = [](LiveWidget& w, float x, float y, float width, float height, const Rect& in) {
        w.set_property("x", Value::number(x)), w.set_property("y", Value::number(y));
        w.set_property("w", Value::number(width)), w.set_property("h", Value::number(height));
        w.set_property("pack_pw", Value::number(in.w)), w.set_property("pack_ph", Value::number(in.h));
    };
    std::shared_ptr<LiveWidget> b = model->copy();
    b->rename(name);
    b->set_property("x", Value::number(box.x)), b->set_property("y", Value::number(box.y));
    b->set_property("w", Value::number(box.w)), b->set_property("h", Value::number(box.h));
    b->set_property("tooltip_key", Value::string(std::string(kOwnHelp) + tip));
    if (const auto bg = b->child("bg")) {
        place(*bg, art_x - size / 2 - box.x, art_y - size / 2 - box.y, size, size, box);
        bg->set_property("image_path", Value::string(std::string(kAutoArt) + picture + ".png"));
    }
    if (const auto label = b->child("label")) {
        auto& p = label->data.properties;
        p.erase(std::remove_if(p.begin(), p.end(), [](const Property& q) { return q.name == "key" || q.name == "key_page"; }), p.end());
        label->set_property("text", Value::string(words));
        place(*label, label_x - 18 - box.x, label_y - 10 - box.y, 36, 20, box);
    }
    page->append(b);
    std::weak_ptr<LiveWidget> self = b;
    if (const auto bg = b->child("bg"))
        if (const Value cls = rt_.vm().lookup("main::menu::MChaseActor"); cls.p) bg->set("actor", rt_.vm().call(cls, std::vector<Value>{Value::of(Kind::Module, bg)}));
    const auto actor = [self](const char* what) {
        return script::Vm::native(what, [self, what](script::Vm& vm, const Value&, script::Args) {
            const auto w = self.lock();
            const auto bg = w ? w->child("bg") : nullptr;
            if (bg && bg->actor)
                if (const Value f = vm.attribute(vm.attribute(Value::of(Kind::Module, bg), "actor"), what); f.p) vm.call(f, std::vector<Value>{});
            return Value::integer(2);
        });
    };
    b->define("onFocusEnter", actor("doStart"));
    b->define("onFocusLeave", actor("doStop"));
    std::weak_ptr<AutoShop> me = weak_from_this();
    b->define("onActivate", script::Vm::native("onActivate", [me, press](script::Vm& vm, const Value&, script::Args) {
        const auto a = me.lock();
        if (!a) return Value{};
        // (as the wheel shop: not while a championship waits to be taken up again)
        if (!a->record() || a->n_.state().suspended) return a->sound("disable"), Value::integer(2);
        a->sound("ok");
        press(vm);
        return Value::integer(2);
    }));
}

void AutoShop::install() {
    if (rt_.is_prologue() || !n_.db().db) return;
    const std::shared_ptr<LiveWidget> first = rt_.vm().lookup("GTmodeProject::GTAutoRoot").as<LiveWidget>();
    const std::shared_ptr<LiveWidget> page = rt_.vm().lookup("GTmodeProject::WheelMakerRoot").as<LiveWidget>();
    if (!first || !page || first->child("Workshop") || !page->child("Pane") || page->members.find("onInitialize") == page->members.end()) return;
    Runtime* r = &rt_;
    add_button(first, "Workshop", "engine", {166, 163, 100, 95}, 227, 257, 117, 216.5f, 214.7f, t("Motor y caja", "Engine swap"),
               t("Motor, turbo, caja y transmisi\xC3\xB3n de cualquier coche en el tuyo.", "The engine, turbo, gearbox and drivetrain of any car in yours."),
               [r](script::Vm&) { r->ask_workshop(); });
    // (reached to the right of the car wash, over the oil)
    if (const auto b = first->child("Workshop")) b->data.properties.push_back(property_of("navigate_target", "rectangle", {"-56", "0", "156", "95"}));
    rt_.workshop_bought = [r] {
        const Value shown = r->vm().lookup("GTmodeProject::GTAutoRoot"), refresh = r->vm().lookup("GTmodeProject::refreshMoney");
        if (shown.p && refresh.p) r->vm().call(refresh, std::vector<Value>{shown});
    };
    std::weak_ptr<AutoShop> me = weak_from_this();
    std::weak_ptr<LiveWidget> to = page;
    add_button(first, "Suspension", "suspension", {30, 316, 78, 98}, 69, 404, 91.5f, 68.9f, 355.6f, t("Suspensi\xC3\xB3n", "Suspension"),
               t("Altura de cada eje de este coche.", "The ride height of each of this car's axles."), [me, r, to](script::Vm& vm) {
                   const auto a = me.lock();
                   const auto p = to.lock();
                   const Value start = vm.lookup("GTmodeProject::start_page");
                   if (!a || !p || !start.p) return;
                   a->mode_ = Mode::Height;
                   vm.then_call(start, {r->context(), Value::of(Kind::Module, p)}, [](script::Vm&, const Value&) { return Value::integer(2); });
               });
    // The makers' page: its own scripts first, then ours over it; put back before its own as it closes.
    page_ = page;
    const Value enter = page->members.at("onInitialize")->value;
    const auto last = page->members.find("onFinalize");
    const Value leave = last != page->members.end() ? last->second->value : Value{};
    page->define("onInitialize", script::Vm::native("onInitialize", [me, enter](script::Vm& vm, const Value&, script::Args args) {
        vm.then_call(enter, std::vector<Value>(args.begin(), args.end()), [me](script::Vm&, const Value& v) {
            if (const auto a = me.lock()) a->open();
            return v;
        });
        return Value{};
    }));
    page->define("onFinalize", script::Vm::native("onFinalize", [me, leave](script::Vm& vm, const Value&, script::Args args) {
        if (const auto a = me.lock()) a->close();
        if (leave.p) vm.then_call(leave, std::vector<Value>(args.begin(), args.end()));
        return Value{};
    }));
    rt_.own_keys = [me](Key k) { const auto a = me.lock(); return a && a->key(k); };
    rt_.own_step = [me] { if (const auto a = me.lock()) a->step(); };
    rt_.own_shown = [me] { const auto a = me.lock(); return a && a->shown(); };
}

std::optional<AutoShop::Range> AutoShop::range() {
    const CarRecord* r = record();
    if (!r || !n_.db().db) return std::nullopt;
    const ByteSpan row = db::part_row(*n_.db().db, equipment(*r).part(sim::Equipment::Suspension));
    if (row.size() < 0xC) return std::nullopt;
    Range g;
    for (size_t a = 0; a < 2; ++a) g.lo[a] = rd16(row, 6 * a), g.hi[a] = std::max(g.lo[a], int(rd16(row, 6 * a + 2))), g.sold[a] = std::clamp(int(rd16(row, 6 * a + 4)), g.lo[a], g.hi[a]);
    // (one that can be set goes as far as the player likes)
    if (g.lo[0] < g.hi[0] || g.lo[1] < g.hi[1]) g.lo[0] = g.lo[1] = kLowestRide, g.hi[0] = g.hi[1] = kHighestRide;
    return g;
}

// Each picture: the suspension's button is there while the car's fitted suspension can be set.
void AutoShop::step() {
    LiveWidget* page = rt_.current_page();
    if (!page || page->name != "GTAutoRoot") return;
    const std::shared_ptr<LiveWidget> b = page->child("Suspension");
    if (!b) return;
    const std::optional<Range> g = range();
    const s32 on = g && g->can_set();
    if (b->data.number("visible", 1) != float(on)) b->set_property("visible", Value::integer(on)), b->set_property("can_focus", Value::integer(on));
}

// ---------------------------------------------------------------------------------------------
// The page
// ---------------------------------------------------------------------------------------------

std::shared_ptr<LiveWidget> AutoShop::face() {
    const auto p = page_.lock();
    return p ? p->child("CarFace") : nullptr;
}

void AutoShop::help(const std::string& words) {
    const auto p = page_.lock();
    if (!p) return;
    std::shared_ptr<LiveWidget> tips = p->child("ToolTip");
    if (!tips)
        if (const auto common = p->child("Common")) tips = common->child("ToolTip");
    if (const auto tip = tips ? tips->child("tip") : nullptr; tip && tip->data.text("value") != words) tip->set_property("value", Value::string(words));
}

void AutoShop::refresh_money() {
    const auto p = page_.lock();
    const Value refresh = rt_.vm().lookup("GTmodeProject::refreshMoney");
    if (p && refresh.p) rt_.vm().call(refresh, std::vector<Value>{Value::of(Kind::Module, p)});
}

// The makers' lists as the shop's scripts give them: the car's maker's, today's used ones, each maker's.
void AutoShop::read_wheels() {
    wheels_.tabs.clear();
    script::Vm& vm = rt_.vm();
    const auto page = page_.lock();
    const auto pane = page ? page->child("Pane") : nullptr;
    const auto clip = pane ? pane->child("clip") : nullptr;
    const auto space = clip ? clip->child("space") : pane;
    if (!space) return;
    const auto shop = vm.lookup("GTmodeProject::WheelShopRoot").as<LiveWidget>();
    const auto labels = [](const Value& list) {
        std::vector<std::string> out;
        if (const std::vector<Value>* items = list.items())
            for (const Value& v : *items)
                if (v.kind == Kind::String) out.push_back(v.as_string());
        return out;
    };
    const auto add = [&](std::string name, std::vector<std::string> wheels, int price, bool used) {
        if (!wheels.empty()) wheels_.tabs.push_back({std::move(name), std::move(wheels), price, used});
    };
    if (const auto maker = space->child("maker")) {
        const std::string tuner = vm.attribute(Value::of(Kind::Module, maker), "tuner").to_string();
        add(rt_.translate(Value::of(Kind::Module, page), "TunerName", tuner), labels(vm.lookup("GTmodeProject::WheelShopRoot::current_list")), 1000, false);
    }
    if (shop) {
        shop->define("is_maker_wheels", Value::integer(0));
        shop->define("current_wheel_maker", Value::string("used"));
        if (const Value list = vm.lookup("GTmodeProject::WheelShopRoot::getWheelList"); list.p) add(t("Usadas", "Used"), labels(vm.call(list, std::vector<Value>{})), 500, true);
        shop->define("current_wheel_maker", Value{});
    }
    static const std::map<std::string, std::string> names{{"bridgestone", "Bridgestone"}, {"bbs", "BBS"}, {"dunlop", "Dunlop"}, {"enkei", "Enkei"},         {"falken", "Falken"},
                                                          {"oz", "OZ"},                   {"rays", "Rays"}, {"speedline", "Speedline"}, {"yokohama", "Yokohama"}};
    for (const auto& b : space->children) {
        if (!b->is_composite() || b->name.empty() || b->name == "maker" || b->name == "used") continue;
        std::string name = b->name;
        if (const auto it = names.find(name); it != names.end()) name = it->second;
        else
            for (const auto& c : b->children)
                if (c->is("TextFace") && !c->data.text("text").empty()) name = c->data.text("text");
        add(name, labels(vm.lookup("GTmodeProject::WheelData::" + b->name + "_carlist")), 500, false);
    }
}

void AutoShop::read_fitted(const CarRecord& r, const std::string& car) {
    u64 code;
    std::memcpy(&code, r.active() + 0xF0, 8);
    const db::CarEntry* entry = n_.db().car(car);
    wheels_.fitted = code == kNoCode ? std::string() : n_.db().label(code);
    wheels_.shown = code == kNoCode && entry ? entry->model : wheels_.fitted;
}

void AutoShop::open() {
    const auto page = page_.lock();
    const CarRecord* r = record();
    const auto car = face();
    if (!page || !r || !car || !n_.db().db) return;
    const std::string label = n_.state().garage[size_t(n_.state().riding_car)].car;
    const sim::Equipment eq = equipment(*r);
    std::array<float, 4> box{1.3f, 1.7f, 2.1f, 2.1f};
    if (const auto b = race::car_box(*n_.db().db, label)) box = *b;
    if (mode_ == Mode::Height) {
        const std::optional<Range> g = range();
        if (!g) return;
        HeightPage h;
        h.stand.box = box;
        const int at[2] = {eq.h(sim::Equipment::RideFront), eq.h(sim::Equipment::RideRear)};
        for (int a = 0; a < 2; ++a) h.lo[a] = g->lo[a], h.hi[a] = g->hi[a], h.sold[a] = g->sold[a], h.now[a] = h.was[a] = at[a] ? at[a] : g->sold[a]; // (none kept: the part's own)
        height_ = std::move(h);
    } else {
        const std::optional<sim::WheelSize> tires = sim::tire_row_sizes(*n_.db().db, eq);
        if (!tires) return;
        WheelPage w;
        w.stand.box = box, w.wheelbase = race::read_car_spec(*n_.db().db, label).wheelbase;
        w.fit = WheelFit(*tires, sim::WheelSize::read(r->active()));
        w.name_of = [this](const WheelPage::Tab& tab, size_t i) {
            script::Vm& vm = rt_.vm();
            const Value name = vm.lookup("GTmodeProject::getWheelName");
            return name.p ? vm.call(name, std::vector<Value>{rt_.context(), Value::string(tab.wheels[i]), Value::integer(tab.used || tab.price == 1000)}).to_string() : tab.wheels[i];
        };
        wheels_ = std::move(w);
        category_ = rt_.vm().lookup("GTmodeProject::WheelShopRoot::current_wheel_category").to_string();
        read_fitted(*r, label);
        read_wheels();
        wheels_.tab = std::min(1, std::max(0, int(wheels_.tabs.size()) - 1));
    }
    held_ = 0;
    // The game's own page gives way.
    for (const char* own : {"Pane"})
        if (const auto w = page->child(own)) w->set_property("visible", Value::integer(0));
    if (const auto head = page->child("Title"))
        if (const auto words = head->child("bg0")) words->set_property("visible", Value::integer(0));
    if (const auto head = page->child("Title"))
        if (const auto name = head->child("bg")) name->set_property("visible", Value::integer(mode_ == Mode::Wheels));
    if (panel) page->remove(panel);
    panel = std::make_shared<LiveWidget>();
    panel->data.type = "Composite";
    panel->data.properties.push_back(property_of("geometry", "rectangle", {"0", "0", "640", "480"}));
    panel->rename("OwnPanel");
    page->append(panel);
    rt_.set_focus(*page, nullptr);
    car->stand = std::make_shared<CarStand>();
    open_ = true;
    show();
}

void AutoShop::close() {
    if (const auto car = face()) {
        car->stand.reset();
        auto& p = car->data.properties;
        p.erase(std::remove_if(p.begin(), p.end(), [](const Property& q) { return q.name == "wheel"; }), p.end());
    }
    if (const auto page = page_.lock()) {
        if (panel) page->remove(panel);
        if (const auto w = page->child("Pane")) w->set_property("visible", Value::integer(1));
    }
    if (panel) panel->remove_children(), panel.reset();
    open_ = false, mode_ = Mode::Wheels;
}

bool AutoShop::key(Key k) {
    if (!shown()) return false;
    const u64 now = rt_.frame();
    held_ = now - last_key_ <= 12 ? held_ + 1 : 0;
    last_key_ = now, done_ = false;
    if (k == Key::Cancel) return false; // (the page's own: back to GT Auto; close() leaves the car as it was)
    const PageDid did = mode_ == Mode::Wheels ? wheels_.key(k, held_ > 8 ? 2 : 1) : height_.key(k, held_ > 24 ? 5 : held_ > 8 ? 2 : 1);
    if (did == PageDid::Moved) sound("cursor");
    if (did == PageDid::Set) sound("ok");
    if (did == PageDid::Undone) sound("cancel");
    if (did == PageDid::Accepted) mode_ == Mode::Wheels ? buy_wheels() : save_height();
    if (did != PageDid::Nothing) show();
    return true;
}

void AutoShop::show() {
    const auto car = face();
    if (!panel || !car || !car->stand || !record()) return;
    panel->remove_children(), places.clear();
    const bool es = rt_.language() == "ES";
    sim::Equipment eq = equipment(*record());
    CarPlace stand;
    std::string words;
    if (mode_ == Mode::Wheels) {
        if (const auto own = wheels_.fit.own()) own->write(eq.bytes.data());
        else sim::WheelSize::clear(eq.bytes.data());
        if (const std::string wheel = wheels_.chosen(); !wheel.empty()) car->set_property("wheel", Value::string(wheel));
        else {
            auto& p = car->data.properties;
            p.erase(std::remove_if(p.begin(), p.end(), [](const Property& q) { return q.name == "wheel"; }), p.end());
        }
        wheels_.cost = "Cr. " + (price() ? money_text(price()) : std::string("0"));
        wheels_.draw(*this, es), stand = wheels_.stand;
        words = done_ ? t("Comprado y puesto.", "Bought and fitted.") : wheels_.help(es);
    } else {
        eq.set_h(sim::Equipment::RideFront, u16(height_.now[0])), eq.set_h(sim::Equipment::RideRear, u16(height_.now[1]));
        height_.draw(*this, es), stand = height_.stand;
        words = done_ ? t("Altura guardada.", "Height saved.") : height_.help(es);
    }
    std::copy(eq.bytes.begin(), eq.bytes.begin() + 0x178, car->stand->sheet.begin());
    car->stand->middle = stand.middle, car->stand->ground = stand.ground, car->stand->per_meter = stand.scale;
    help(words);
}

// ---------------------------------------------------------------------------------------------
// The wheels
// ---------------------------------------------------------------------------------------------

void AutoShop::buy_wheels() {
    CarRecord* r = record();
    if (!r || !wheels_.changed()) return sound("disable");
    const int cost = price();
    GameState& s = n_.state();
    if (s.money < cost) {
        sound("disable");
        // (the game's own word for it)
        if (const Value ask = rt_.vm().lookup("GTmodeProject::sureEnoughMoney"); ask.p) rt_.queue_function(ask, {rt_.context(), Value::integer(cost)}, "GT Auto: not enough credits");
        return;
    }
    s.money -= cost;
    const auto own = wheels_.fit.own();
    for (int i = 0; i < 3; ++i) {
        if (own) own->write(r->sheet(i));
        else sim::WheelSize::clear(r->sheet(i));
    }
    if (wheels_.wheel >= 0) {
        const WheelPage::Tab tab = wheels_.tabs[size_t(wheels_.tab)];
        const std::string label = wheels_.chosen();
        script::Vm& vm = rt_.vm();
        if (const Value diary = vm.attribute(vm.attribute(vm.lookup("main::game"), "calendar"), "putBuyWheelEvent"); diary.p)
            vm.call(diary, std::vector<Value>{Value::string(label), Value::string(category_), Value::integer(tab.used)});
        car_call("setTireCategoryWheel", {Value::string(category_), Value::string(label)});
        car_call("syncWheel", {});
        read_fitted(*r, n_.state().garage[size_t(n_.state().riding_car)].car);
    }
    wheels_.fit.was = own.value_or(wheels_.fit.stock), wheels_.fit.now = wheels_.fit.was, wheels_.wheel = -1;
    refresh_money();
    sound("ok"), done_ = true;
}

// ---------------------------------------------------------------------------------------------
// The ride height
// ---------------------------------------------------------------------------------------------

void AutoShop::save_height() {
    CarRecord* r = record();
    if (!r || (height_.now[0] == height_.was[0] && height_.now[1] == height_.was[1])) return sound("disable");
    // (the sheet in use, as the suspension's settings page: setSuspensionSetting 12 and 13)
    u8* eq = r->active();
    for (int a = 0; a < 2; ++a) {
        const u32 at = a ? sim::Equipment::RideRear : sim::Equipment::RideFront;
        eq[at] = u8(height_.now[a]), eq[at + 1] = u8(height_.now[a] >> 8);
        height_.was[a] = height_.now[a];
    }
    sound("ok"), done_ = true;
}

} // namespace

void add_auto_shop(GameNatives& n) {
    const auto first = n.rt.vm().lookup("GTmodeProject::GTAutoRoot").as<LiveWidget>();
    if (!first || first->child("Workshop")) return;
    auto shop = std::make_shared<AutoShop>(n);
    n.rt.keep_alive(shop);
    shop->install();
}

} // namespace gt4r::menu
