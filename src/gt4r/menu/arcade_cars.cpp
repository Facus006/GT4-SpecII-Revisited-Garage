// The player's kept cars in the rest of Arcade (battle_cars.h): "My cars" in the mode selection's free place, a new car picked on the
// game's own makers' and showroom pages, and a kept one raced in the single race and the time trial, with opponents like it.

#include "gt4r/menu/battle_cars.h"

#include "base/file.h"
#include "base/log.h"
#include "gt4r/menu/game_internal.h"
#include "gt4r/menu/runtime.h"
#include "gt4r/sim/pit_tires.h"

#include <SDL3/SDL_filesystem.h>

#include <algorithm>
#include <sstream>

namespace gt4r::menu {

using script::Args;
using script::Value;
using script::Vm;

namespace {

void drop(LiveWidget& w, std::initializer_list<const char*> names) {
    std::erase_if(w.data.properties, [&](const Property& q) { return std::any_of(names.begin(), names.end(), [&](const char* n) { return q.name == n; }); });
}
void say(const std::shared_ptr<LiveWidget>& w, const std::string& words) {
    if (!w) return;
    drop(*w, {"key", "key_page"});
    w->set_property("text", Value::string(words));
}
void place(const std::shared_ptr<LiveWidget>& w, float x, float wide) {
    if (w) w->set_property("x", Value::number(x)), w->set_property("w", Value::number(wide));
}
void show(const std::shared_ptr<LiveWidget>& w, bool on) {
    if (w) w->set_property("visible", Value::integer(on));
}
// A function of a page or a widget with ours around it: `ours` answers with the game's own called or not.
using Around = std::function<Value(Vm&, const Value& own, Args)>;
bool around(LiveWidget& w, const char* name, Around ours) {
    const auto it = w.members.find(name);
    if (it == w.members.end()) return false;
    const Value own = it->second->value;
    w.define(name, Vm::native(name, [own, ours](Vm& vm, const Value&, Args a) { return ours(vm, own, a); }));
    return true;
}
Value then(Vm& vm, const Value& own, Args a, std::function<void()> after) {
    vm.then_call(own, std::vector<Value>(a.begin(), a.end()), [after](Vm&, const Value& v) {
        after();
        return v;
    });
    return Value{};
}
Value on(Vm& vm, const Value& own, Args a) {
    return then(vm, own, a, [] {});
}

} // namespace

LiveWidget* BattleCars::arcade(const char* page) const {
    const std::shared_ptr<LiveWidget> w = n_.rt.vm().lookup(std::string("ArcadeProject::") + page).as<LiveWidget>();
    return w.get(); // (the project keeps it)
}

void BattleCars::go(const char* page) {
    LiveWidget* const to = arcade(page);
    if (LiveWidget* const top = arcade("TopRoot"); to && top && to->name == "GameRoot") {
        // The mode selection lies over the title's page, as the courses' page goes back to it.
        const Value home = Vm::native("home", [under = widget_value(top->self()), over = widget_value(to->self())](Vm& vm, const Value&, Args a) {
            const Value context = a.empty() ? Value{} : a[0], start = vm.attribute(context, "startPage");
            const Value pan = vm.attribute(vm.attribute(context, "transition"), "panOutIn");
            vm.then_call(pan, std::vector<Value>{context}, [start, under, over](Vm& vm, const Value&) {
                vm.then_call(start, std::vector<Value>{under, over}, [](Vm&, const Value& v) { return v; });
                return Value{};
            });
            return Value{};
        });
        return n_.rt.queue_function(home, {n_.rt.context()}, "My cars: back to the mode selection");
    }
    Value start = n_.rt.vm().lookup("ArcadeProject::start_page");
    if (!start.p) start = n_.rt.vm().lookup("start_page");
    if (!to || !start.p) return LOG_WARN("My cars: Arcade's page %s is not there", page);
    n_.rt.queue_function(start, {n_.rt.context(), widget_value(to->self())}, "My cars: to a page");
}

void BattleCars::start_new() {
    LiveWidget* const modes = arcade("GameRoot");
    if (!modes) return;
    // (the battle's: its makers' page has the saves' garages too, and nothing of a race is asked)
    making_ = true, solo_ = false;
    modes->define("current_game", Value::string("SplitBattle")), modes->define("forward", Value::integer(0));
    go("MakerRoot");
}

void BattleCars::picked(const std::string& car, const CarRecord& record) {
    making_ = false;
    // (driven as the player drove last)
    Vm& vm = n_.rt.vm();
    const Value option = vm.lookup("main::game::option");
    const auto on = [&](const char* name) { return option.p && vm.attribute(option, name).truthy(); };
    use(kOwn, car, record), name_[kOwn].clear(), set_drive(kOwn, {!on("automatic_gear"), on("assist_asm") ? 2 : on("assist_tcs") ? 1 : 0, -1});
    then_ = Ask{Ask::Build, kOwn};
    go("GameRoot");
}

std::string BattleCars::refused(const std::string& car) const {
    Vm& vm = n_.rt.vm();
    LiveWidget *const courses = arcade("CourseRoot"), *const modes = arcade("GameRoot");
    if (!courses || !modes) return {};
    const Value own[1] = {Value::string(car)};
    const auto answer = [&](const char* name) { return vm.call(vm.attribute(vm.lookup("main::menu::MCarData"), name), own).truthy(); };
    const auto dirt = courses->members.find("isDirt");
    if (dirt != courses->members.end() && vm.call(dirt->second->value, std::vector<Value>{}).truthy() && !answer("IsDirtRunnable"))
        return t("Este auto no puede correr en tierra ni en nieve.", "This car cannot run on dirt or snow.");
    const auto game = modes->members.find("current_game");
    if (game != modes->members.end() && game->second->value.to_string() == "SingleRace" && answer("RaceForbidden")) return t("Este auto no puede correr carreras.", "This car cannot race.");
    return {};
}

// The driving options' popup over the makers' page, as the showroom opens it: it reads the showroom's car.
void BattleCars::race(const Kept& k) {
    LiveWidget *const showroom = arcade("CarRoot"), *const popup = arcade("SettingPopup");
    if (!showroom || !popup || popup->members.find("open") == popup->members.end()) return;
    use(kSolo, k.car, k.record), name_[kSolo] = k.name, set_drive(kSolo, k.drive);
    racing_ = {k.car, k.record, even_}, solo_ = true;
    const auto keep = [&](const char* name) { const auto it = showroom->members.find(name); return it == showroom->members.end() ? Value{} : it->second->value; };
    was_car_ = keep("current_car"), was_color_ = keep("last_color_index");
    showroom->define("current_car", Value::string(k.car)), showroom->define("last_color_index", Value::integer(std::max<int>(s8(k.record.active()[0x18]), 0)));
    if (const auto face = showroom->child("CarFace"))
        if (const auto data = face->member(n_.rt.vm(), widget_value(face), "car_data")) data->set(n_.rt.vm(), make_car_value(n_, player_[kSolo].car));
    n_.rt.queue_function(popup->members.at("open")->value, {n_.rt.context()}, "My cars: the driving options");
}

void BattleCars::add_to_arcade() {
    Runtime& rt = n_.rt;
    if (rt.is_prologue() || !n_.db().db) return;
    LiveWidget *const modes = arcade("GameRoot"), *const makers = arcade("MakerRoot"), *const showroom = arcade("CarRoot"), *const popup = arcade("SettingPopup"), *const courses = arcade("CourseRoot");
    if (!modes || !makers || !showroom || !popup || !courses || modes->members.count("own_cars")) return;
    for (const LiveWidget* w : {modes, makers, showroom, popup})
        if (w->members.find("onInitialize") == w->members.end()) return;
    const auto button = modes->child("LANBattle"), scroll = showroom->child("ColScroll");
    const auto colors = scroll ? scroll->child("SelectBox") : nullptr;
    const auto model = makers->child("Favorite"), pane = popup->child("Pane");
    if (!button || !colors || !model || !pane || !pane->child("Open") || makers->members.find("onCancel") == makers->members.end() || modes->members.find("doGame") == modes->members.end()) return;
    modes->define("own_cars", Value::integer(1));
    making_ = solo_ = false, then_.reset();
    BattleCars* const me = this; // (the runtime's, which outlives its pages)

    // The mode selection: the free place is the LAN battle's, which this game never shows.
    say(button->child("label"), t("Mis autos", "My cars"));
    if (const auto icon = button->child("bg0")) icon->set_property("image_path", Value::string("image/gt4r/mycars.png"));
    button->set_property("tooltip", Value::integer(1));
    button->set_property("tooltip_key", Value::string(std::string(kOwnHelp) + t("Mis autos: arm\xC3\xA1 autos a tu gusto y guardalos para correr.",
                                                                              "My cars: build cars to your liking and keep them to race.")));
    button->define("onActivate", Vm::native("onActivate", [me](Vm&, const Value&, Args) {
        me->sound("ok"), me->ask(Ask::Mine, kOwn);
        return Value::integer(2);
    }));
    around(*modes, "onInitialize", [me](Vm& vm, const Value& own, Args a) {
        return then(vm, own, a, [me] {
            me->making_ = me->solo_ = false;
            LiveWidget* const page = me->arcade("GameRoot");
            const auto b = page ? page->child("LANBattle") : nullptr;
            if (!b) return;
            show(b, true), show(page->child("LANBattleBG"), true);
            b->set("insensitive", Value::integer(0));
            if (me->then_) me->asked_ = std::exchange(me->then_, std::nullopt), me->n_.rt.set_focus(*page, b);
        });
    });
    around(*modes, "doGame", [me](Vm& vm, const Value& own, Args a) {
        if (me->solo_) {
            const std::shared_ptr<LiveWidget> row = me->n_.rt.vm().lookup("ArcadeProject::SettingPopup::Pane::Rivals::OptionMenu").as<LiveWidget>();
            if (row) me->even_ = row->index() == 0;
            me->racing_.even = me->even_;
        }
        return on(vm, own, a);
    });

    // The makers' page: a new car's (the course chosen last does not count), or a kept car to race.
    around(*courses, "isDirt", [me](Vm& vm, const Value& own, Args a) { return me->making_ ? Value::integer(0) : on(vm, own, a); });
    const std::shared_ptr<LiveWidget> mine = model->copy();
    mine->rename("OwnMine");
    makers->append(mine);
    if (const auto info = mine->child("info")) mine->remove(info);
    say(mine->child("label"), t("Mis autos", "My cars"));
    mine->define("onFocusEnter", Vm::native("onFocusEnter", [me, tip = t("Correr con un auto que armaste y guardaste en Mis autos.", "Race a car you built and kept in My cars.")](Vm&, const Value&, Args) {
        LiveWidget* const page = me->arcade("MakerRoot");
        const auto bar = page ? page->child("ToolTip") : nullptr;
        if (const auto line = bar ? bar->child("tip") : nullptr) line->set("value", Value::string(tip));
        return Value::integer(2);
    }));
    mine->define("onActivate", Vm::native("onActivate", [me](Vm&, const Value&, Args) {
        me->sound("ok"), me->ask(Ask::Mine, kSolo);
        return Value::integer(2);
    }));
    around(*makers, "onInitialize", [me](Vm& vm, const Value& own, Args a) {
        return then(vm, own, a, [me] {
            me->solo_ = false;
            LiveWidget *const page = me->arcade("MakerRoot"), *const modes = me->arcade("GameRoot");
            if (!page || !modes) return;
            const std::string game = modes->members.count("current_game") ? modes->members.at("current_game")->value.to_string() : std::string();
            const bool races = !me->making_ && (game == "SingleRace" || game == "TimeTrial");
            const auto b = page->child("OwnMine"), tab = page->child("Tab"), favorite = page->child("Favorite");
            show(b, races);
            if (b) b->set_property("can_focus", Value::integer(races));
            // Four in the row where the page has three.
            const auto fit = [](const std::shared_ptr<LiveWidget>& w, float x, float wide, float inset) {
                if (!w) return;
                place(w, x, wide);
                const float high = w->data.number("h");
                for (const auto& c : w->children) {
                    const bool words = c->name == "label" || c->name == "info";
                    place(c, words ? inset : 0, words ? wide - 2 * inset : wide);
                    c->set_property("pack_pw", Value::number(wide)), c->set_property("pack_ph", Value::number(high)); // (laid out for this size)
                }
            };
            if (races) {
                if (tab) fit(tab->child("Maker"), 22, 168, 8), fit(tab->child("History"), 192, 152, 8);
                fit(favorite, 354, 122, 8), fit(b, 486, 132, 8);
            } else fit(favorite, 470, 140, 16);
        });
    });
    around(*makers, "onCancel", [me](Vm& vm, const Value& own, Args a) {
        if (!me->making_) return on(vm, own, a);
        me->sound("cancel");
        me->then_ = Ask{Ask::Mine, kOwn};
        me->go("GameRoot");
        return Value::integer(2);
    });
    around(*showroom, "onInitialize", [me](Vm& vm, const Value& own, Args a) {
        // (the showroom's own car again, after one of ours stood in its place)
        if (LiveWidget* const page = me->arcade("CarRoot"); page && (me->was_car_.p || me->was_color_.is_number())) page->define("current_car", me->was_car_), page->define("last_color_index", me->was_color_);
        me->was_car_ = {}, me->was_color_ = {}, me->solo_ = false;
        return on(vm, own, a);
    });
    around(*colors, "onActivate", [me](Vm& vm, const Value& own, Args a) {
        LiveWidget* const page = me->arcade("CarRoot");
        if (!me->making_ || !page) return on(vm, own, a);
        const auto value = [&](const char* name) { return page->members.count(name) ? page->members.at(name)->value : Value{}; };
        const std::string car = value("current_car").to_string();
        const Value color = value("last_color_index");
        CarRecord record;
        if (!set_car(me->n_.db(), record, car, color.is_number() ? int(color.as_float()) : 0)) return on(vm, own, a);
        me->sound("next");
        if (const Value close = value("unset_col_select"); close.p) me->n_.rt.queue_function(close, {me->n_.rt.context()}, "My cars: the colors closed");
        me->picked(car, record);
        return Value::integer(2);
    });

    // The driving options: a car of a save's garage for My cars, else a kept car's own choices, and its opponents.
    around(*popup, "openInGarage", [me](Vm& vm, const Value& own, Args a) {
        CarHandle* const c = me->making_ && a.size() > 1 ? car_handle(a[1]) : nullptr;
        if (!c || c->label.empty()) return on(vm, own, a);
        me->picked(c->label, CarRecord(c->record()));
        return Value{};
    });
    around(*popup, "onCancel", [me](Vm& vm, const Value& own, Args a) {
        me->solo_ = false;
        return on(vm, own, a);
    });
    around(*popup, "onInitialize", [me](Vm& vm, const Value& own, Args a) {
        LiveWidget* const page = me->arcade("SettingPopup");
        const auto pane = page ? page->child("Pane") : nullptr;
        const auto open = pane ? pane->child("Open") : nullptr;
        if (open && !pane->child("Rivals")) { // (the convertibles' row, once its script filled it)
            const std::shared_ptr<LiveWidget> row = open->copy();
            row->rename("Rivals");
            say(row->child("label"), me->t("Rivales", "Rivals"));
            const auto menu = row->child("OptionMenu"), drawn = menu ? menu->child("popup") : nullptr, list = drawn ? drawn->child("vbox") : nullptr;
            if (list) {
                say(list->child("close") ? list->child("close")->child("label") : nullptr, me->t("Parejos", "Even"));
                say(list->child("open") ? list->child("open")->child("label") : nullptr, me->t("Los de siempre", "As ever"));
            }
            pane->append(row, open.get());
        }
        return then(vm, own, a, [me] {
            LiveWidget *const page = me->arcade("SettingPopup"), *const modes = me->arcade("GameRoot");
            const auto pane = page ? page->child("Pane") : nullptr;
            const auto rivals = pane ? pane->child("Rivals") : nullptr;
            if (!rivals || !modes) return;
            Vm& vm = me->n_.rt.vm();
            const auto choose = [&](const char* row, int i) {
                const auto r = pane->child(row);
                const auto menu = r ? r->child("OptionMenu") : nullptr;
                if (!menu || menu->insensitive() || i < 0) return;
                if (const Value set = vm.attribute(widget_value(menu), "setIndex"); set.p) vm.call(set, std::vector<Value>{me->n_.rt.context(), Value::integer(i)});
            };
            const bool single = me->solo_ && modes->members.count("current_game") && modes->members.at("current_game")->value.to_string() == "SingleRace";
            show(rivals, single);
            if (!me->solo_) return;
            if (single) choose("Rivals", me->even_ ? 0 : 1);
            // The car's own way of being driven, as it was kept.
            const BattleDrive d = me->drive(kSolo);
            choose("Mission", d.manual), choose("Assist", d.aids);
            int kind = d.tire;
            if (kind < 0) {
                sim::Equipment eq;
                std::copy_n(me->racing_.record.active(), sim::Equipment::kSize, eq.bytes.begin());
                kind = int(sim::tire_kind(*me->n_.db().db, eq, 1));
            }
            const Value car[1] = {Value::string(me->racing_.car)};
            const bool road = vm.call(vm.attribute(vm.lookup("main::menu::MCarData"), "IsTireNormal"), car).truthy();
            if (kind >= 0 && kind <= 10) choose("Tire", road ? kind : std::max(kind - 6, 0));
        });
    });
}

// ---------------------------------------------------------------------------------------------
// The kept cars' own laps: battle_times.txt, a line each (the disc, the car's name, the course, the milliseconds)
// ---------------------------------------------------------------------------------------------

std::string BattleCars::times_path() const { return n_.config.data_dir.empty() ? std::string() : n_.config.data_dir + "/battle_times.txt"; }

void BattleCars::load_laps() {
    if (std::exchange(laps_loaded_, true) || times_path().empty()) return;
    const std::optional<Bytes> file = gt3r::read_host_file(times_path());
    if (!file) return;
    std::istringstream in(std::string(file->begin(), file->end()));
    for (std::string line; std::getline(in, line);) {
        std::vector<std::string> part(1);
        for (char c : line)
            if (c == '\t') part.emplace_back();
            else if (c != '\r') part.back() += c;
        if (part.size() != 4) continue;
        const long ms = std::strtol(part[3].c_str(), nullptr, 10);
        if (ms > 0 && ms < 360'000'000) laps_.push_back({part[1], part[2], u32(ms)}), laps_.back().disc = part[0];
    }
}

void BattleCars::save_laps() {
    if (times_path().empty()) return;
    std::string out;
    for (const Lap& l : laps_) out += l.disc + "\t" + l.name + "\t" + l.course + "\t" + std::to_string(l.ms) + "\n";
    const std::string fresh = times_path() + ".new";
    if (!gt3r::write_host_file(fresh, ByteSpan(reinterpret_cast<const u8*>(out.data()), out.size())) || !SDL_RenamePath(fresh.c_str(), times_path().c_str())) LOG_WARN("My cars: %s cannot be written", times_path().c_str());
}

void BattleCars::lap(const std::string& course, u32 ms) {
    const std::string& name = name_[kSolo];
    if (name.empty() || course.empty() || ms == 0) return;
    load_laps();
    const auto it = std::find_if(laps_.begin(), laps_.end(), [&](const Lap& l) { return l.name == name && l.course == course; });
    if (it != laps_.end() && it->ms <= ms) return;
    if (it != laps_.end()) laps_.erase(it);
    laps_.insert(laps_.begin(), {name, course, ms, tag()});
    save_laps();
    LOG_INFO("My cars: %s, best lap on %s: %u ms", name.c_str(), course.c_str(), ms);
}

std::vector<BattleCars::Lap> BattleCars::laps(const std::string& name) {
    load_laps();
    std::vector<Lap> out;
    for (const Lap& l : laps_)
        if (l.name == name) out.push_back(l);
    return out;
}

std::string BattleCars::course_name(const std::string& label) const {
    if (LiveWidget* const popup = arcade("SettingPopup"))
        if (const std::string s = n_.rt.translate(widget_value(popup->self()), "CourseName", label); s != label && !s.empty()) return s;
    for (const db::CourseEntry& c : n_.db().courses)
        if (c.label == label && !c.name.empty()) return c.name;
    return label;
}

} // namespace gt4r::menu
