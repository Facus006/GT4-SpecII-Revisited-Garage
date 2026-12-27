// The 2 Player Battle's cars (menu/battle_cars.h), over the page both are chosen on, as GT Auto's own pages look (game_page.h): the page
// a car is built on before the race, its wheels, suspension and driving, the name it is kept under, and My cars, those kept.
// Everything here is for nothing and touches no garage.

#include "gt4r/app/app.h"
#include "gt4r/app/car_picker.h"
#include "gt4r/app/game_page.h"
#include "gt4r/app/name_entry.h"
#include "gt4r/menu/battle_cars.h"
#include "gt4r/menu/workshop.h"


#include <algorithm>
#include <cmath>

namespace gt4r {

namespace {

using menu::BattleCars;
using menu::CarBuild;
using menu::Key;
using menu::kBar;
using menu::kDim;
using menu::kGold;
using menu::kLeft;
using menu::kRight;
using menu::kText;
using menu::PageDid;

// The wheels, or the suspension, of a car being built: GT Auto's page (auto_pages.h).
class PartsScreen : public Screen {
public:
    PartsScreen(App& app, menu::Runtime& menus, std::shared_ptr<CarBuild> build, std::string name, bool wheels) : g_(GamePage::of(app, menus)), b_(std::move(build)), name_(std::move(name)), wheels_(wheels) {
        was_ = b_->record;
        if (wheels_) wheel_ = b_->wheel_page();
        else height_ = b_->height_page();
    }

    void update(App& app, double) override {
        GamePage::Mouse at;
        int speed;
        const auto k = g_->key(at, speed);
        PageDid did = PageDid::Nothing;
        if (at.clicked >= 0) did = wheels_ ? wheel_.click(at.clicked, at.x) : height_.click(at.clicked, at.x);
        else if (k == Key::Cancel) return b_->record = was_, g_->sound("cancel"), app.pop();
        else if (k) did = wheels_ ? wheel_.key(*k, speed > 1 ? 2 : 1) : height_.key(*k, speed);
        switch (did) {
        case PageDid::Nothing: return;
        case PageDid::Moved: g_->sound("cursor"); break;
        case PageDid::Set: g_->sound("ok"); break;
        case PageDid::Undone: g_->sound("cancel"); break;
        case PageDid::Kit: {
            // (another suspension brings its own heights)
            g_->sound("cursor");
            const menu::HeightPage p = height_;
            b_->set_suspension(p.kit);
            height_ = b_->height_page(), height_.together = p.together, height_.row = -1;
            return;
        }
        case PageDid::Accepted: break;
        }
        if (wheels_) b_->record = was_, b_->put(wheel_);
        else b_->put(height_);
        if (did == PageDid::Accepted) g_->sound("ok"), app.pop();
    }

    void render(App&, Ui& ui) override {
        GamePage& g = *g_;
        g.begin();
        g.ground("WheelMakerRoot", "GT Auto", name_);
        // (laid out first: the page says where the car stands)
        menu::AutoPanel measure;
        measure.panel = std::make_shared<menu::LiveWidget>();
        menu::CarPlace stand;
        if (wheels_) wheel_.draw(measure, g.spanish()), stand = wheel_.stand;
        else height_.draw(measure, g.spanish()), stand = height_.stand;
        measure.panel->remove_children();
        g.car_side(b_->car(), b_->paint(), b_->record.active(), b_->wheel_label(), stand.middle, stand.ground, stand.scale);
        g.layer("WheelMakerRoot");
        if (wheels_) wheel_.draw(g, g.spanish());
        else height_.draw(g, g.spanish());
        g.help(wheels_ ? wheel_.help(g.spanish()) : height_.help(g.spanish()));
        g.render(ui);
    }

private:
    std::shared_ptr<GamePage> g_;
    std::shared_ptr<CarBuild> b_;
    std::string name_;
    bool wheels_;
    menu::CarRecord was_;
    menu::WheelPage wheel_;
    menu::HeightPage height_;
};

// The paint, the wing or the weight of a car being built, over GT Auto's paint booth and wing shop.
class BodyScreen : public Screen {
public:
    enum What { Paint, Wing, Weight };
    BodyScreen(App& app, menu::Runtime& menus, std::shared_ptr<CarBuild> build, std::string name, What what) : g_(GamePage::of(app, menus)), b_(std::move(build)), name_(std::move(name)), what_(what) {
        was_ = b_->record;
        if (what_ == Paint) n_ = int(b_->paints().size()), at_ = b_->paint();
        else if (what_ == Wing) n_ = int(b_->wings().size()), at_ = int(std::find(b_->wings().begin(), b_->wings().end(), b_->wing()) - b_->wings().begin());
        else {
            n_ = b_->weights(), at_ = b_->weight();
            for (int i = 0; i < n_; ++i) b_->set_weight(i), kg_.push_back(b_->figures().weight);
            b_->record = was_;
        }
        at_ = at_ >= 0 && at_ < n_ ? at_ : 0;
        shown_ = float(at_);
    }

    void update(App& app, double) override {
        shown_ += (float(at_) - shown_) * 0.3f;
        GamePage::Mouse at;
        int speed;
        const auto k = g_->key(at, speed);
        if (at.clicked >= 800 && at.clicked < 800 + n_) {
            if (at.clicked - 800 == at_) return done(app);
            return choose(at.clicked - 800);
        }
        if (at.wheel != 0) return choose(at_ - (at.wheel > 0 ? 1 : -1));
        if (!k) return;
        switch (*k) {
        case Key::Left:
        case Key::Up:
        case Key::L1: return choose(at_ - 1);
        case Key::Right:
        case Key::Down:
        case Key::R1: return choose(at_ + 1);
        case Key::Accept: return done(app);
        case Key::Square:
            g_->sound("cancel");
            b_->record = was_;
            at_ = what_ == Paint ? b_->paint() : what_ == Weight ? b_->weight() : int(std::find(b_->wings().begin(), b_->wings().end(), b_->wing()) - b_->wings().begin());
            at_ = at_ >= 0 && at_ < n_ ? at_ : 0;
            return;
        case Key::Cancel: return b_->record = was_, g_->sound("cancel"), app.pop();
        default: return;
        }
    }

    void render(App&, Ui& ui) override {
        GamePage& g = *g_;
        g.begin();
        const char* const page = what_ == Paint ? "CarPaintRoot" : "WingShopRoot";
        g.ground(page, "GT Auto", name_);
        g.car_front(b_->car(), b_->paint(), b_->record.active(), b_->wheel_label());
        g.layer("WheelMakerRoot");
        g.title(what_ == Paint ? g.t("Pintura", "Paint") : what_ == Wing ? g.t("Aler\xC3\xB3n", "Wing") : g.t("Peso", "Weight"));
        std::string words;
        if (what_ == Paint) words = paints(g);
        else if (what_ == Wing) words = wings(g);
        else words = weights(g);
        g.layer("WheelMakerRoot");
        g.cell(kLeft, 403, kRight - kLeft, 23, false);
        g.keys(403, 23, {{"cross", g.t("Aceptar", "Accept")}, {"square", g.t("Deshacer", "Undo")}, {"triangle", g.t("Salir", "Leave")}}, kLeft + 12, 142);
        g.help(words);
        g.render(ui);
    }

private:
    void choose(int i) {
        i = std::clamp(i, 0, n_ - 1);
        if (i == at_) return;
        at_ = i, g_->sound("cursor");
        if (what_ == Paint) b_->set_paint(i);
        else if (what_ == Wing) b_->set_wing(b_->wings()[size_t(i)]);
        else b_->set_weight(i);
    }
    void done(App& app) { g_->sound("ok"), app.pop(); }

    std::string paints(GamePage& g) {
        const auto& all = b_->paints();
        g.fill(0, 333, 640, 66, kBar);
        g.layer("CarPaintRoot");
        const float step = std::min(28.0f, 580.0f / float(std::max(n_, 1))), wide = step * 0.66f, left = 320 - step * float(n_) / 2;
        for (int i = 0; i < n_; ++i) {
            const float x = left + step * float(i) + (step - wide) / 2, up = i == at_ ? 5.0f : 0.0f;
            g.fill(x + 1.5f, 341.5f - up, wide, 34, {0, 0, 0, 130});
            g.chip(x, 339 - up, wide, 34, all[size_t(i)].chip.data());
            g.place(800 + i, x - 2, 334, step, 44);
        }
        g.point(left + step * float(at_), 336, step, 36);
        const std::string name = all.empty() ? std::string() : all[size_t(at_)].name;
        g.text(20, 378, 600, 20, name, 0.66f, kGold, 4);
        return g.t("Los colores de f\xC3\xA1" "brica de este auto.", "This car's own colors.");
    }

    std::string wings(GamePage& g) {
        constexpr float kW = 116, kH = 85, kY = 292;
        const auto& all = b_->wings();
        g.fill(0, kY - 4, 640, kH + 28, kBar);
        g.layer("WingShopRoot");
        const float first = std::clamp(shown_ - 2.2f, 0.0f, std::max(0.0f, float(n_) - 5.4f));
        for (int i = 0; i < n_; ++i) {
            const float x = 8 + (float(i) - first) * kW;
            if (x < -kW || x > 640) continue;
            if (i == at_) g.fill(x + 3, kY, kW - 6, kH, menu::kChosen), g.fill(x + 3, kY + kH - 2, kW - 6, 2, kGold);
            g.art("image/piece/wing_mini/" + (i ? all[size_t(i)] : std::string("default")) + ".png", x + 1, kY + 1, kW - 2, kH - 2);
            g.place(800 + i, x, kY, kW, kH);
            if (i == at_) g.point(x + 20, kY + 14, kW - 40, kH - 28);
        }
        g.text(20, kY + kH + 1, 600, 20, at_ ? g.words("WingShopRoot", all[size_t(at_)]) : g.t("El de serie", "As sold"), 0.66f, kGold, 4);
        return g.t("El aler\xC3\xB3n suma carga atr\xC3\xA1s: m\xC3\xA1s agarre en curvas r\xC3\xA1pidas.", "A wing adds downforce at the rear: more grip in fast corners.");
    }

    std::string weights(GamePage& g) {
        const float w = (kRight - kLeft + 2) / 4;
        g.fill(0, 336, 640, 60, kBar);
        for (int i = 0; i < n_; ++i) {
            const float x = 320 - w * float(n_) / 2 + w * float(i);
            g.cell(x, 340, w - 2, 52, i == at_);
            g.text(x, 343, w - 2, 20, i ? g.t("Etapa ", "Stage ") + std::to_string(i) : g.t("De serie", "Stock"), 0.62f, i == at_ ? kGold : kText, 4);
            g.text(x, 363, w - 2, 26, std::to_string(kg_[size_t(i)]) + " kg", 0.8f, kText, 4);
            g.place(800 + i, x, 340, w - 2, 52);
            if (i == at_) g.point(x + 10, 344, w - 22, 44);
        }
        return n_ < 2 ? g.t("Este auto no tiene reducci\xC3\xB3n de peso.", "This car has no weight reduction.") : g.t("Reducci\xC3\xB3n de peso: las etapas del taller del juego.", "Weight reduction: the tune shop's stages.");
    }

    std::shared_ptr<GamePage> g_;
    std::shared_ptr<CarBuild> b_;
    std::string name_;
    What what_;
    menu::CarRecord was_;
    int n_ = 0, at_ = 0;
    float shown_ = 0;
    std::vector<int> kg_;
};

// The driving options in the game's window of them.
class DriveWindow {
public:
    void open(std::vector<int> tires) { tires_ = std::move(tires), row_ = 0, open_ = true; }
    bool is_open() const { return open_; }
    void update(GamePage& g, BattleCars& cars, int player) {
        GamePage::Mouse at;
        int speed;
        const auto k = g.key(at, speed);
        if (at.clicked == 700 + kRows) return g.sound("ok"), void(open_ = false);
        if (at.clicked >= 700 && at.clicked < 700 + kRows) return row_ = at.clicked - 700, step(g, cars, player, at.x < 372 ? -1 : 1);
        if (!k) return;
        switch (*k) {
        case Key::Up:
        case Key::Down: {
            const int to = std::clamp(row_ + (*k == Key::Up ? -1 : 1), 0, kRows);
            if (to != row_) row_ = to, g.sound("cursor");
            return;
        }
        case Key::Left:
        case Key::Right: return step(g, cars, player, *k == Key::Left ? -1 : 1);
        case Key::Accept:
            if (row_ < kRows) return ++row_, g.sound("cursor");
            [[fallthrough]];
        case Key::Cancel:
        case Key::Circle: return g.sound("ok"), void(open_ = false);
        default: return;
        }
    }
    void draw(GamePage& g, const BattleCars& cars, int player, const std::function<std::string(int)>& tire_name) {
        constexpr float w = 380, h = 176, x = (640 - w) / 2, y = 130;
        g.window(x, y, w, h, g.t("Opciones de conducci\xC3\xB3n", "Driving options"));
        const menu::BattleDrive d = cars.drive(player);
        const std::string names[kRows] = {g.t("Transmisi\xC3\xB3n", "Transmission"), g.t("Ayudas", "Aids"), g.t("Neum\xC3\xA1ticos", "Tires")};
        const std::string values[kRows] = {d.manual ? g.t("Manual", "Manual") : g.t("Autom\xC3\xA1tica", "Automatic"), d.aids == 0 ? g.t("Ninguna", "None") : d.aids == 1 ? "TCS" : "TCS + ASM",
                                           d.tire < 0 ? g.t("Los del auto", "The car's own") : tire_name(d.tire)};
        for (int i = 0; i < kRows; ++i) {
            const float ry = y + 30 + 32 * float(i);
            const bool on = i == row_;
            g.dark(x + 16, ry, 120, 26, names[i], 3);
            g.fill(x + 142, ry, 222, 26, on ? menu::Rgba{204, 138, 36, 255} : menu::Rgba{132, 130, 142, 255});
            g.fill(x + 143, ry + 1, 220, 12, on ? menu::Rgba{236, 184, 86, 255} : menu::Rgba{206, 204, 212, 255}), g.fill(x + 143, ry + 13, 220, 12, on ? menu::Rgba{222, 164, 62, 255} : menu::Rgba{182, 180, 190, 255});
            g.art("image/gt4r/left.png", x + 148, ry + 8, 10, 10, GamePage::kInk), g.art("image/gt4r/right.png", x + 348, ry + 8, 10, 10, GamePage::kInk);
            g.dark(x + 160, ry, 186, 26, values[i], 4);
            g.place(700 + i, x + 142, ry, 222, 26);
            if (on) g.point(x + 142, ry, 222, 26);
        }
        g.button(320 - 66, y + h - 38, 132, g.t("Aceptar", "OK"), row_ == kRows), g.place(700 + kRows, 320 - 66, y + h - 38, 132, 27);
        if (row_ == kRows) g.point(320 - 66, y + h - 38, 132, 27);
    }

private:
    static constexpr int kRows = 3;
    void step(GamePage& g, BattleCars& cars, int player, int d) {
        menu::BattleDrive now = cars.drive(player);
        if (row_ == 0) now.manual = !now.manual;
        else if (row_ == 1) now.aids = (now.aids + d + 3) % 3;
        else if (row_ == 2) {
            const int n = int(tires_.size()) + 1;
            const int at = now.tire < 0 ? 0 : int(std::find(tires_.begin(), tires_.end(), now.tire) - tires_.begin()) + 1, to = ((at >= n ? 0 : at) + d + n) % n;
            now.tire = to ? tires_[size_t(to - 1)] : -1;
        } else return;
        cars.set_drive(player, now), g.sound("cursor");
    }
    std::vector<int> tires_;
    int row_ = 0;
    bool open_ = false;
};

class BattleCarScreen : public Screen {
public:
    // `list`: opened from My cars' own list, which is under it.
    BattleCarScreen(App& app, menu::Runtime& menus, int player, bool list) : g_(GamePage::of(app, menus)), battle_(menus.battle), player_(player), list_(list) {
        cars_ = CarCatalog::of(app);
        build_ = battle_->build(player);
        drove_ = battle_->drive(player);
        // The tires' names: the race's words in the game's language.
        if (gt3r::Vfs* vfs = app.vfs())
            for (const std::string& region : {menus.language(), std::string("US"), std::string("GB"), std::string("JP")})
                if (const std::optional<Bytes> file = vfs->read("rtext/race" + region + ".rt2"); file && menu::TextTable::is_table(*file)) {
                    words_.emplace(menu::TextTable::parse(*file));
                    break;
                }
    }

    void on_event(App&, const SDL_Event& e) override { name_.event(e); }

    void update(App& app, double) override {
        if (!build_) return app.pop();
        if (name_.is_open()) {
            if (const auto r = name_.update(app, *g_); r == NameEntry::Result::Done) keep(app);
            return;
        }
        if (ask_.open()) return ask_.update(*g_);
        if (drive_.is_open()) return drive_.update(*g_, *battle_, player_);
        for (int i = 0; i < kItems; ++i) grown_[size_t(i)] += ((i == at_ ? 1.0f : 0.0f) - grown_[size_t(i)]) * 0.25f;
        GamePage::Mouse at;
        int speed;
        const auto k = g_->key(at, speed);
        if (at.over >= 600 && at.over < 600 + kItems && at.over != at_ + 600) at_ = at.over - 600, note_.clear();
        if (at.clicked >= 600 && at.clicked < 600 + kItems) return at_ = at.clicked - 600, press(app);
        if (!k) return;
        switch (*k) {
        case Key::Up:
        case Key::Down:
        case Key::Left:
        case Key::Right: return move(*k);
        case Key::Accept: return press(app);
        case Key::Square:
            if (!build_->changed()) return g_->sound("disable");
            g_->sound("ok");
            return ask_.ask(g_->t("Deshacer", "Undo"), {g_->t("\xC2\xBF" "Dejar el auto como entr\xC3\xB3 a esta p\xC3\xA1gina?", "Put the car back as it came to this page?")},
                            {{g_->t("Deshacer", "Undo"), [this] { build_ = battle_->build(build_->car(), menu::CarRecord(build_->first)); }}, {g_->t("Cancelar", "Cancel"), {}}}, 1);
        case Key::Cancel:
            if (!unsaved()) return g_->sound("cancel"), leave(app);
            g_->sound("ok");
            if (own())
                return ask_.ask(g_->t("Salir", "Leave"), {g_->t("\xC2\xBF" "Guardar este auto antes de salir?", "Keep this car before leaving?")},
                                {{g_->t("Guardar", "Keep"), [this, &app] { done(app); }}, {g_->t("No guardar", "Do not"), [this, &app] { leave(app); }}, {g_->t("Cancelar", "Cancel"), {}}});
            return ask_.ask(g_->t("Salir", "Leave"), {g_->t("\xC2\xBF" "Dejarle los cambios al auto?", "Leave the changes on the car?")},
                            {{g_->t("Dejarlos", "Leave them"), [this, &app] { done(app); }}, {g_->t("Sacarlos", "Take them off"), [this, &app] { build_->record = build_->first, leave(app); }}});
        default: return;
        }
    }

    void render(App&, Ui& ui) override {
        if (!build_) return;
        GamePage& g = *g_;
        g.begin();
        g.ground("GTAutoRoot", "GT Auto", who() + "   " + cars_->name(build_->car()));
        g.layer("GTAutoRoot");
        if (const auto logo = g.piece("GTAutoRoot/Title"))
            if (const auto words = logo->child("bg0")) logo->remove(words);
        g.car_front(build_->car(), build_->paint(), build_->record.active(), build_->wheel_label());
        g.layer("GTAutoRoot");
        figures(g);
        for (int i = 0; i < kItems; ++i) {
            const Item& it = kItem[i];
            g.layer(it.page);
            g.icon(it.picture, it.x, it.y, it.w, it.h, g.spanish() ? it.es : it.en, it.label_x, it.label_y, grown_[size_t(i)]);
            if (i == kPaint && !build_->paints().empty()) { // (the shop's: a chip of the car's color on the brush's card)
                const float k = 1 + 0.16f * grown_[size_t(i)];
                g.chip(it.x - 3.2f * k, it.y - 19.5f * k, 12.7f * k, 47 * k, build_->paints()[size_t(std::clamp(build_->paint(), 0, int(build_->paints().size()) - 1))].chip.data());
            }
            g.place(600 + i, it.x - std::max(it.w, 60.0f) / 2, it.y - it.h / 2, std::max(it.w, 60.0f), it.label_y + 10 - it.y + it.h / 2);
        }
        const Item& now = kItem[at_];
        if (!ask_.open() && !drive_.is_open() && !name_.is_open()) g.point(now.x - now.w * 0.36f, now.y - now.h * 0.4f, now.w * 0.72f, now.h * 0.8f);
        g.help(note_.empty() ? g.spanish() ? now.help_es : now.help_en : note_);
        if (drive_.is_open()) drive_.draw(g, *battle_, player_, [this](int kind) { return tire_name(kind); });
        if (ask_.open()) ask_.draw(g);
        if (name_.is_open()) name_.draw(g);
        g.render(ui);
    }

private:
    enum { kEngine, kSuspension, kWheels, kPaint, kWing, kWeight, kDriving, kKeep, kGo, kItems };
    struct Item {
        const char *page, *picture;
        float x, y, w, h, label_x, label_y;
        const char *es, *en, *help_es, *help_en;
    };
    static constexpr Item kItem[kItems] = {
        {"GTAutoRoot", "image/gt4r/engine.png", 190, 226, 112, 112, 192, 270, "Motor y caja", "Engine shop", "Motor, turbo, caja, transmisi\xC3\xB3n y preparaci\xC3\xB3n. Gratis.", "Engine, turbo, gearbox, drivetrain and tune. For nothing."},
        {"GTAutoRoot", "image/gt4r/suspension.png", 66, 346, 92, 92, 66, 396, "Suspensi\xC3\xB3n", "Suspension", "Etapa de la suspensi\xC3\xB3n y altura de cada eje.", "The suspension's stage and each axle's height."},
        {"GTAutoRoot", "image/gtmode/gtauto/wheel_icon.png", 160, 349, 72, 80, 160, 396, "Ruedas", "Wheels", "Marca, ancho, perfil y pulgadas de las llantas.", "The wheels' make, width, profile and rim."},
        {"GTAutoRoot", "image/gtmode/gtauto/paint_icon.png", 246, 346, 30, 90, 246, 396, "Pintura", "Paint", "Los colores de f\xC3\xA1" "brica del auto.", "The car's own colors."},
        {"GTAutoRoot", "image/gtmode/gtauto/wing_icon.png", 338, 346, 118, 82, 338, 396, "Aler\xC3\xB3n", "Wing", "Los alerones de GT Auto.", "GT Auto's wings."},
        {"GTAutoRoot", "image/gt4r/weight.png", 434, 348, 74, 74, 434, 396, "Peso", "Weight", "Reducci\xC3\xB3n de peso, por etapas.", "Weight reduction, by stages."},
        {"HomeRoot", "image/gtmode/home/option.png", 572, 112, 74, 70, 572, 157, "Conducci\xC3\xB3n", "Driving", "Caja autom\xC3\xA1tica o manual, ayudas y neum\xC3\xA1ticos.", "Automatic or manual, aids and tires."},
        {"HomeRoot", "image/gtmode/home/save.png", 572, 222, 82, 76, 572, 268, "Guardar", "Keep", "Guardar este auto en Mis autos.", "Keep this car in My cars."},
        {"TuningRoot", "image/gtmode/tuneshop/completecar.png", 552, 342, 114, 77, 552, 396, "\xC2\xA1Listo!", "Ready!", "Terminar con este auto.", "Done with this car."}};

    void figures(GamePage& g) {
        const CarBuild::Figures& f = build_->figures();
        g.fill(36, 130, 184, 50, kBar);
        const auto line = [&](float y, const std::string& name, const std::string& v, const menu::Rgba& c) { g.text(44, y, 80, 16, name, 0.46f, kText, 3), g.text(112, y, 100, 16, v, 0.56f, c, 5); };
        line(131, g.t("Potencia", "Power"), battle_->power_text(f.ps), kGold);
        line(147, g.t("Par motor", "Torque"), std::to_string(int(std::lround(f.kgfm * 9.80665f))) + " Nm", kText);
        line(163, g.t("Peso", "Weight"), std::to_string(f.weight) + " kg", kText);
    }

    // To the nearest one that way.
    void move(Key k) {
        const float dx = k == Key::Left ? -1.0f : k == Key::Right ? 1.0f : 0.0f, dy = k == Key::Up ? -1.0f : k == Key::Down ? 1.0f : 0.0f;
        int to = at_;
        float least = 1e9f;
        for (int i = 0; i < kItems; ++i) {
            const float x = kItem[i].x - kItem[at_].x, y = kItem[i].y - kItem[at_].y;
            const float along = x * dx + y * dy, off = std::fabs(x * dy) + std::fabs(y * dx);
            if (i == at_ || along < 24) continue;
            if (const float d = along + 1.6f * off; d < least) least = d, to = i;
        }
        if (to != at_) at_ = to, note_.clear(), g_->sound("cursor");
    }

    void press(App& app) {
        g_->sound("ok"), note_.clear();
        const std::string name = cars_->name(build_->car());
        switch (at_) {
        case kEngine: return app.push(make_workshop_screen(app, g_->menus(), build_->workshop()));
        case kSuspension: return app.push(std::make_unique<PartsScreen>(app, g_->menus(), build_, name, false));
        case kWheels: return app.push(std::make_unique<PartsScreen>(app, g_->menus(), build_, name, true));
        case kPaint: return app.push(std::make_unique<BodyScreen>(app, g_->menus(), build_, name, BodyScreen::Paint));
        case kWing:
            if (build_->wings().empty()) return void(note_ = g_->t("Este auto no lleva alerones.", "This car takes no wing."));
            return app.push(std::make_unique<BodyScreen>(app, g_->menus(), build_, name, BodyScreen::Wing));
        case kWeight:
            if (build_->weights() < 2) return void(note_ = g_->t("El juego no tiene reducci\xC3\xB3n de peso para este auto.", "The game has no weight reduction for this car."));
            return app.push(std::make_unique<BodyScreen>(app, g_->menus(), build_, name, BodyScreen::Weight));
        case kDriving: return drive_.open(build_->tires());
        case kKeep: return leaving_ = false, ask_name();
        case kGo: return done(app);
        default: return;
        }
    }

    bool own() const { return player_ == BattleCars::kOwn; }
    std::string who() const { return own() ? g_->t("Mis autos", "My cars") : g_->t("Jugador ", "Player ") + std::to_string(player_ + 1); }
    bool unsaved() const {
        if (was_kept_ && kept_.bytes == build_->record.bytes && same(drove_, battle_->drive(player_))) return false;
        // (a new car of My cars' is nowhere until it is kept)
        return build_->changed() || (own() && ((!was_kept_ && battle_->name(player_).empty()) || !same(drove_, battle_->drive(player_))));
    }
    static bool same(const menu::BattleDrive& a, const menu::BattleDrive& b) { return a.manual == b.manual && a.aids == b.aids && a.tire == b.tire; }
    void ask_name() {
        const std::string now = battle_->name(player_);
        name_.open(now.empty() ? cars_->name(build_->car()) : now);
    }
    void keep(App& app) {
        std::string name = name_.text();
        while (!name.empty() && name.back() == ' ') name.pop_back();
        while (!name.empty() && name.front() == ' ') name.erase(name.begin());
        if (name != battle_->name(player_) && battle_->find(name) >= 0) // (another car's)
            return ask_.ask(g_->t("Guardar", "Keep"), {g_->t("Ya hay un auto con ese nombre:", "There is a car of that name:"), name, g_->t("\xC2\xBF" "Reemplazarlo?", "Replace it?")},
                            {{g_->t("Reemplazar", "Replace"), [this, &app, name] { keep_as(app, name); }}, {g_->t("Otro nombre", "Another"), [this, name] { name_.open(name); }}}, 1);
        keep_as(app, name);
    }
    void keep_as(App& app, const std::string& name) {
        if (!battle_->keep(name, build_->car(), build_->record, battle_->drive(player_))) return void(note_ = g_->t("No se pudo guardar.", "It could not be kept."));
        battle_->set_name(player_, name);
        kept_ = build_->record, was_kept_ = true, drove_ = battle_->drive(player_);
        if (leaving_) return leave(app);
        note_ = g_->t("Guardado en Mis autos: ", "Kept in My cars: ") + name;
    }
    void leave(App& app) {
        if (!own()) battle_->use(player_, build_->car(), build_->record);
        else if (!list_) battle_->ask(BattleCars::Ask::Mine, BattleCars::kOwn);
        app.pop();
    }
    // Ready: kept when the player wants it.
    void done(App& app) {
        if (!unsaved()) return leave(app);
        if (own()) {
            leaving_ = true;
            const std::string name = battle_->name(player_);
            return name.empty() ? ask_name() : keep_as(app, name);
        }
        ask_.ask(g_->t("Guardar", "Keep"), {g_->t("\xC2\xBF" "Guardar este auto en Mis autos?", "Keep this car in My cars?"), g_->t("Si no, queda solo para estas carreras.", "If not, it is for these races only.")},
                 {{g_->t("Guardar", "Keep"), [this] { leaving_ = true, ask_name(); }}, {g_->t("No", "No"), [this, &app] { leave(app); }}}, 1);
    }

    std::string tire_name(int kind) const {
        char key[16];
        std::snprintf(key, sizeof key, "Tire_%02d", kind);
        if (words_) {
            if (const std::string* s = words_->find("RaceDisplay", key)) return *s;
            for (const std::string& page : words_->pages())
                if (const std::string* s = words_->find(page, key)) return *s;
        }
        return g_->t("Tipo ", "Kind ") + std::to_string(kind + 1);
    }

    std::shared_ptr<GamePage> g_;
    std::shared_ptr<BattleCars> battle_;
    int player_;
    std::shared_ptr<CarBuild> build_;
    std::shared_ptr<CarCatalog> cars_;
    std::optional<menu::TextTable> words_;
    GameAsk ask_;
    NameEntry name_;
    DriveWindow drive_;
    int at_ = kEngine;
    std::array<float, kItems> grown_{};
    menu::CarRecord kept_;
    bool was_kept_ = false, leaving_ = false, list_ = false;
    menu::BattleDrive drove_; // as last kept
    std::string note_;
};

} // namespace

std::unique_ptr<Screen> make_battle_car_screen(App& app, menu::Runtime& menus, int player) { return std::make_unique<BattleCarScreen>(app, menus, player, false); }

std::unique_ptr<Screen> make_my_cars_screen(App& app, menu::Runtime& menus, int player) {
    const std::shared_ptr<GamePage> g = GamePage::of(app, menus);
    const std::shared_ptr<BattleCars> battle = menus.battle;
    const std::shared_ptr<CarCatalog> cars = CarCatalog::of(app);
    const bool own = player == BattleCars::kOwn, solo = player == BattleCars::kSolo;
    GameCarList l;
    l.title = g->t("Mis autos", "My cars"), l.header = own || solo ? g->t("Modo Arcade", "Arcade mode") : g->t("Jugador ", "Player ") + std::to_string(player + 1), l.makers = false;
    l.empty = g->t("Todav\xC3\xAD" "a no guardaste ning\xC3\xBAn auto.", "You have not kept a car yet.");
    l.read = [battle, cars, missing = g->t("no est\xC3\xA1", "missing")] {
        std::vector<GameCarList::Car> out;
        for (const BattleCars::Kept& k : battle->mine()) out.push_back({k.here ? k.car : "", k.name, k.here ? cars->name(k.car) : k.car, k.here ? battle->power_text(k.ps) : missing, k.ps});
        return out;
    };
    l.cars = l.read();
    if (const int at = battle->find(battle->name(player)); at >= 0) l.at = at;
    l.record = [battle](int i) -> std::optional<menu::CarRecord> {
        const auto& all = battle->mine();
        return size_t(i) < all.size() && all[size_t(i)].here ? std::optional<menu::CarRecord>(all[size_t(i)].record) : std::nullopt;
    };
    l.wheel = [battle](const menu::CarRecord& r) { return battle->wheel_label(r); };
    l.notes = [battle](int i) {
        std::vector<std::pair<std::string, std::string>> out;
        const auto& all = battle->mine();
        if (size_t(i) >= all.size()) return out;
        for (const BattleCars::Lap& lap : battle->laps(all[size_t(i)].name)) {
            char time[32];
            std::snprintf(time, sizeof time, "%u'%02u.%03u", lap.ms / 60000, lap.ms / 1000 % 60, lap.ms % 1000);
            out.emplace_back(battle->course_name(lap.course), time);
        }
        return out;
    };
    l.notes_title = g->t("Mejores vueltas en contrarreloj", "Best time trial laps");
    l.removed = [battle](int i) { battle->forget(size_t(i)); };
    App* a = &app;
    menu::Runtime* m = &menus;
    if (own) {
        l.fresh_words = g->t("Nuevo auto", "New car");
        l.fresh = [battle] { battle->start_new(); };
        const std::string gone = g->t("Falta el mod de este auto.", "This car's mod is missing.");
        l.actions = {{g->t("Modificar", "Modify"), [battle, a, m, gone](int i) -> std::string {
                          const BattleCars::Kept k = battle->mine()[size_t(i)];
                          if (!k.here) return gone;
                          battle->use(BattleCars::kOwn, k.car, k.record), battle->set_name(BattleCars::kOwn, k.name), battle->set_drive(BattleCars::kOwn, k.drive);
                          a->push(std::make_unique<BattleCarScreen>(*a, *m, BattleCars::kOwn, true));
                          return {};
                      }},
                     {g->t("Duplicar", "Duplicate"), [battle, no = g->t("No se pudo duplicar.", "It could not be copied.")](int i) { return battle->duplicate(size_t(i)) < 0 ? no : std::string(); }}};
        l.renamed = [battle, no = g->t("Ya hay un auto con ese nombre.", "There is a car of that name.")](int i, const std::string& name) { return battle->rename(size_t(i), name) ? std::string() : no; };
        return make_game_car_list(app, menus, std::move(l));
    }
    if (solo) l.refused = [battle](int i) { const auto& k = battle->mine()[size_t(i)]; return k.here ? battle->refused(k.car) : std::string(); };
    l.chosen = [battle, a, m, player, solo](int i) {
        const BattleCars::Kept k = battle->mine()[size_t(i)];
        if (!k.here) return;
        if (solo) return battle->race(k);
        battle->use(player, k.car, k.record), battle->set_name(player, k.name), battle->set_drive(player, k.drive);
        a->push(make_battle_car_screen(*a, *m, player));
    };
    return make_game_car_list(app, menus, std::move(l));
}

} // namespace gt4r
