// GT Auto's engine shop: the engine, the turbo, the gearbox and the drivetrain of any car of the disc in the car driven, and the
// engine's tune (menu/workshop.h does the work). A page in the game's look (game_page.h). In Gran Turismo mode nothing is paid or
// fitted until Buy; over the 2 Player Battle's car (Workshop::free) it is all for nothing and leaving keeps it.

#include "gt4r/app/app.h"
#include "gt4r/app/car_picker.h"
#include "gt4r/app/game_page.h"
#include "gt4r/menu/workshop.h"

#include <algorithm>
#include <cmath>

namespace gt4r {

namespace {

using menu::Key;
using menu::kBar;
using menu::kDim;
using menu::kGold;
using menu::kLeft;
using menu::kRight;
using menu::kText;
using menu::Workshop;

std::string commas(s64 v) {
    std::string out = std::to_string(v);
    for (int i = int(out.size()) - 3; i > 0; i -= 3) out.insert(size_t(i), ",");
    return out;
}

// A line of the page: a value stepped, one along a bar, or a car to choose.
struct Line {
    std::string name, value, help;
    std::function<void(int)> step;    // left / right, 1 or more steps
    std::function<void()> press;      // Cross
    float along = -1;                 // 0..1 on its bar, -1 no bar
    std::function<void(float)> slide; // the mouse on the bar
    bool own = true;                  // the value as it came: not gold
};

constexpr int kTabs = 4, kTabPlace = 200, kLinePlace = 220, kBarPlace = 240;
constexpr float kLineTop = 240, kLineStep = 27, kLineH = 25, kLineW = 404, kBarX = kLeft + 262, kBarW = 112;

class WorkshopScreen : public Screen {
public:
    WorkshopScreen(App& app, menu::Runtime& menus, std::shared_ptr<Workshop> shop = nullptr) : g_(GamePage::of(app, menus)) {
        if (shop) shop_ = std::move(shop);
        else if (menus.workshop) shop_ = menus.workshop();
        bought_ = menus.workshop_bought;
        cars_ = CarCatalog::of(app);
        if (shop_) refresh();
    }

    void update(App& app, double) override {
        if (!shop_) return app.pop();
        if (ask_.open()) return ask_.update(*g_);
        GamePage::Mouse at;
        int speed;
        const auto k = g_->key(at, speed);
        std::vector<Line> list = lines(app);
        row_ = std::clamp(row_, 0, int(list.size()) - 1);
        if (at.clicked >= kTabPlace && at.clicked < kTabPlace + kTabs) return to_tab(at.clicked - kTabPlace);
        if (at.clicked >= kBarPlace && at.clicked < kBarPlace + int(list.size())) {
            row_ = at.clicked - kBarPlace;
            if (list[size_t(row_)].slide) list[size_t(row_)].slide(std::clamp((at.x - kBarX) / kBarW, 0.0f, 1.0f)), changed();
            return;
        }
        if (at.clicked >= kLinePlace && at.clicked < kLinePlace + int(list.size())) {
            row_ = at.clicked - kLinePlace;
            Line& l = list[size_t(row_)];
            if (l.press) g_->sound("ok"), l.press();
            else if (l.step) l.step(at.x < kLeft + 200 ? -1 : 1), changed();
            return;
        }
        if (!k) return;
        Line& l = list[size_t(row_)];
        switch (*k) {
        case Key::Up:
        case Key::Down: {
            const int to = std::clamp(row_ + (*k == Key::Up ? -1 : 1), 0, int(list.size()) - 1);
            if (to != row_) row_ = to, g_->sound("cursor");
            return;
        }
        case Key::L1: return to_tab(tab_ - 1);
        case Key::R1: return to_tab(tab_ + 1);
        case Key::Left:
        case Key::Right:
            if (l.step) l.step(*k == Key::Left ? -speed : speed), changed();
            return;
        case Key::Accept:
            if (l.press) g_->sound("ok"), l.press();
            else if (shop_->free()) g_->sound("disable");
            else ask_buy();
            return;
        case Key::Square:
            if (!shop_->free()) ask_buy();
            return;
        case Key::Circle: return shop_->stock(), g_->sound("ok"), note_ = g_->t("Todo de f\xC3\xA1" "brica.", "All as sold."), refresh();
        case Key::Cancel:
            if (shop_->free()) return shop_->buy(), g_->sound("ok"), app.pop();
            if (!shop_->changed()) return g_->sound("cancel"), app.pop();
            return ask_.ask(g_->t("Salir sin comprar", "Leave without buying"), {g_->t("Los cambios que elegiste no se instalan.", "The changes you chose are not fitted.")},
                            {{g_->t("Salir", "Leave"), [&app] { app.pop(); }}, {g_->t("Seguir", "Stay"), {}}}, 1);
        default: return;
        }
    }

    void render(App& app, Ui& ui) override {
        if (!shop_) return;
        GamePage& g = *g_;
        std::vector<Line> list = lines(app);
        row_ = std::clamp(row_, 0, int(list.size()) - 1);
        g.begin();
        g.ground("WingShopRoot", "GT Auto", cars_->name(shop_->car()), shop_->free() ? -1 : shop_->money());
        const menu::CarRecord& r = shop_->now();
        g.car_side(shop_->car(), gt3r::s8(r.active()[0x18]), r.active(), shop_->wheel_label(), 454, 168, 63);
        g.layer("WheelMakerRoot");
        g.title(g.t("Motor y caja", "Engine shop"));
        figures(g);
        tabs(g);
        for (size_t i = 0; i < list.size(); ++i) line(g, list[i], int(i));
        graph(g);
        g.cell(kLeft, 404, kRight - kLeft, 22, false);
        const Line& now = list[size_t(row_)];
        if (shop_->free()) {
            if (now.press) g.keys(404, 22, {{"cross", g.t("Elegir auto", "Choose car")}, {"circle", g.t("Todo de serie", "All stock")}, {"triangle", g.t("Listo", "Done")}}, kLeft + 12, 140);
            else g.keys(404, 22, {{"circle", g.t("Todo de serie", "All stock")}, {"triangle", g.t("Listo", "Done")}}, kLeft + 12, 140);
        } else {
            g.text(kLeft + 10, 404, 130, 22, "Cr. " + commas(price_), 0.66f, kGold, 3);
            if (now.press) g.keys(404, 22, {{"cross", g.t("Elegir", "Choose")}, {"square", g.t("Comprar", "Buy")}, {"circle", g.t("De serie", "Stock")}, {"triangle", g.t("Salir", "Leave")}}, 160, 114);
            else g.keys(404, 22, {{"square", g.t("Comprar", "Buy")}, {"circle", g.t("De serie", "Stock")}, {"triangle", g.t("Salir", "Leave")}}, 274, 114);
        }
        g.help(note_.empty() ? now.help : note_);
        if (ask_.open()) ask_.draw(g);
        g.render(ui);
    }

private:
    void refresh() { was_ = shop_->before(), will_ = shop_->after(), price_ = shop_->price(), curve_was_ = shop_->curve_before(), curve_ = shop_->curve_after(); }
    void changed() { g_->sound("cursor"), note_.clear(), refresh(); }
    void to_tab(int to) {
        to = (to + kTabs) % kTabs;
        if (to != tab_) tab_ = to, row_ = 0, note_.clear(), g_->sound("cursor");
    }

    std::string part_name(Workshop::Kind k, int category) const {
        const GamePage& g = *g_;
        if (k == Workshop::Gearbox) switch (category) {
            case 0: return g.t("De serie", "Stock");
            case 1: return g.t("Relaciones cerradas", "Close ratio");
            case 2: return g.t("Supercerradas", "Super close ratio");
            case 3: return g.t("Totalmente ajustable", "Full custom");
            }
        if (k == Workshop::Turbo && category == 5) return g.t("Original de f\xC3\xA1" "brica", "Factory original");
        if (k == Workshop::Drive && category > 0) return g.t("Diferencial central variable", "Variable center differential");
        return category == 0 ? g.t("De serie", "Stock") : g.t("Etapa ", "Stage ") + std::to_string(category);
    }

    void pick(App& app, Workshop::Kind k, const std::string& title) {
        GameCarList l;
        l.title = title, l.header = cars_->name(shop_->car());
        for (const CarCatalog::Car& c : cars_->cars()) {
            if (!shop_->gives(k, c.label)) continue;
            const int ps = cars_->display_ps(c);
            if (c.label == shop_->donor(k)) l.at = int(l.cars.size());
            l.cars.push_back({c.label, c.name, c.maker, ps ? shop_->power_text(float(ps)) : "-", float(ps)});
        }
        const std::shared_ptr<Workshop> shop = shop_;
        const std::vector<GameCarList::Car> cars = l.cars;
        l.record = [shop, cars](int i) { return shop->as_sold(cars[size_t(i)].label); };
        l.chosen = [this, shop, cars, k](int i) {
            shop->take(k, cars[size_t(i)].label);
            note_.clear(), refresh();
            // (an engine whose figures cannot be worked out in this car does not run in it)
            if (k == Workshop::Engine && will_.ps < 1) shop->stock(), refresh(), note_ = g_->t("Ese motor no funciona en este auto.", "That engine does not run in this car.");
        };
        app.push(make_game_car_list(app, g_->menus(), std::move(l)));
    }

    Line donor(App& app, Workshop::Kind k, const std::string& name, const std::string& title, const std::string& help) {
        const std::string& from = shop_->donor(k);
        Line l;
        l.name = name, l.help = help, l.own = from == shop_->car();
        l.value = l.own ? g_->t("El tuyo", "Your own") : cars_->name(from);
        l.press = [this, a = &app, k, title] { pick(*a, k, title); };
        return l;
    }
    Line kind(Workshop::Kind k, const std::string& name, const std::string& help) {
        const std::vector<Workshop::Option>& list = shop_->options(k);
        const int now = shop_->chosen(k), n = int(list.size());
        Line l;
        l.name = name, l.help = help;
        l.value = now < 0 ? g_->t("La que tiene", "The one it has") : part_name(k, list[size_t(now)].category);
        l.own = now < 0 || list[size_t(now)].category == 0;
        if (n > (now < 0 ? 0 : 1)) l.step = [this, k, now, n](int d) { shop_->choose(k, std::clamp(now + (d < 0 ? -1 : 1), 0, n - 1)); };
        return l;
    }
    static Line bar(std::string name, std::string value, std::string help, int now, int lo, int hi, int step, bool own, std::function<void(int)> set) {
        Line l;
        l.name = std::move(name), l.value = std::move(value), l.help = std::move(help), l.own = own;
        l.along = hi > lo ? std::clamp(float(now - lo) / float(hi - lo), 0.0f, 1.0f) : 0;
        l.step = [=](int d) { set(std::clamp((now / step + d) * step, lo, hi)); };
        l.slide = [=](float f) { set(std::clamp(lo + int(std::lround(f * float(hi - lo) / float(step))) * step, lo, hi)); };
        return l;
    }

    std::vector<Line> lines(App& app) {
        GamePage& g = *g_;
        std::vector<Line> out;
        if (tab_ == 0) {
            out.push_back(donor(app, Workshop::Engine, g.t("Motor de", "Engine of"), g.t("\xC2\xBF" "Qu\xC3\xA9 motor?", "Which engine?"),
                                g.t("El motor de cualquier auto en el tuyo. Viene con su turbo de f\xC3\xA1" "brica.", "Any car's engine in yours. It comes with its own turbo.")));
            power(out), revs(out);
        } else if (tab_ == 1) {
            out.push_back(donor(app, Workshop::Turbo, g.t("Turbo de", "Turbo of"), g.t("\xC2\xBF" "Qu\xC3\xA9 turbo?", "Which turbo?"),
                                g.t("El turbo de cualquier auto en tu motor. Reemplaza al que tra\xC3\xAD" "a.", "Any car's turbo on your engine, in place of its own.")));
            out.push_back(kind(Workshop::Turbo, g.t("Etapa", "Stage"), g.t("M\xC3\xA1s etapa, m\xC3\xA1s potencia. Desde la 2 hay petardeo y explosiones.", "A higher stage, more power. From stage 2 on there are bangs.")));
        } else if (tab_ == 2) tune(out);
        else {
            out.push_back(donor(app, Workshop::Gearbox, g.t("Caja de", "Gearbox of"), g.t("\xC2\xBF" "Qu\xC3\xA9 caja?", "Which gearbox?"), g.t("La caja de cambios de cualquier auto.", "Any car's gearbox.")));
            out.push_back(kind(Workshop::Gearbox, g.t("Tipo de caja", "Gearbox kind"), g.t("La totalmente ajustable se regula en Ajustes.", "The full custom one is set in the settings.")));
            out.push_back(donor(app, Workshop::Drive, g.t("Transmisi\xC3\xB3n de", "Drivetrain of"), g.t("\xC2\xBF" "Qu\xC3\xA9 transmisi\xC3\xB3n?", "Which drivetrain?"),
                                g.t("La transmisi\xC3\xB3n de cualquier auto: cambia qu\xC3\xA9 ruedas empujan.", "Any car's drivetrain: it changes which wheels drive.")));
            out.push_back(kind(Workshop::Drive, g.t("Tipo", "Kind"), g.t("El diferencial central variable reparte la fuerza entre los ejes.", "The variable center differential shares the drive between the axles.")));
            static constexpr const char* kEs[] = {"Trasera (FR)", "Delantera (FF)", "Integral (4WD)", "Trasera, motor central (MR)", "Trasera, motor atr\xC3\xA1s (RR)"};
            static constexpr const char* kEn[] = {"Rear (FR)", "Front (FF)", "All wheels (4WD)", "Rear, mid engine (MR)", "Rear, rear engine (RR)"};
            if (const int d = shop_->drive_layout(); d >= 0 && d < 5) out.push_back({g.t("Tracci\xC3\xB3n", "Drive"), g.spanish() ? kEs[d] : kEn[d], g.t("La da la transmisi\xC3\xB3n elegida.", "Given by the drivetrain chosen."), {}, {}});
        }
        return out;
    }
    void power(std::vector<Line>& out) {
        const int now = shop_->power();
        out.push_back(bar(g_->t("Potencia extra", "Extra power"), std::to_string(now) + "%", g_->t("Cu\xC3\xA1nto rinde el motor. 100% es como viene.", "What the engine makes. 100% is as it comes."), now, Workshop::kLeastPower, Workshop::kMostPower,
                          Workshop::kPowerStep, now == 100, [s = shop_](int v) { s->set_power(v); }));
    }
    void revs(std::vector<Line>& out) {
        const int own = shop_->own_rev_limit(), now = shop_->rev_limit();
        out.push_back(bar(g_->t("L\xC3\xADmite de RPM", "Rev limit"), commas(now), g_->t("A cu\xC3\xA1ntas RPM corta el motor.", "The engine speed it cuts at."), now, std::max(own - 3000, 2500), std::min(own + 4000, 20000), 100, now == own,
                          [s = shop_](int v) { s->set_rev_limit(v); }));
    }
    void tune(std::vector<Line>& out) {
        GamePage& g = *g_;
        const sim::EngineTune tune = shop_->tune();
        const std::shared_ptr<Workshop> s = shop_;
        out.push_back(bar(g.t("Salto del corte", "Limiter's drop"), std::to_string(tune.drop()) + " RPM", g.t("Cu\xC3\xA1nto bajan las RPM en el corte. Menos es un corte m\xC3\xA1s r\xC3\xA1pido.", "How far the engine falls at the limiter. Less is a quicker cut."), tune.drop(),
                          50, 1500, 50, tune.drop() == sim::EngineTune::kGameDrop, [s](int v) { s->set_drop(v); }));
        const bool bangs = shop_->turbo_stage() >= sim::kBangStage;
        const std::string needs = g.t("Necesita turbo etapa 2 o m\xC3\xA1s.", "It needs a stage 2 turbo or more.");
        const auto choice = [&](std::string name, std::vector<std::string> names, int now, std::string help, std::function<void(int)> set) {
            Line l;
            l.name = std::move(name), l.own = now == 0;
            if (!bangs) l.value = g.t("Turbo etapa 2", "Stage 2 turbo"), l.help = needs, l.own = true;
            else {
                const int n = int(names.size());
                l.value = names[size_t(now)], l.help = std::move(help), l.step = [now, n, set](int d) { set((now + (d < 0 ? n - 1 : 1)) % n); };
            }
            out.push_back(std::move(l));
        };
        choice(g.t("Petardeo en el corte", "Bangs on the limiter"), {g.t("No", "No"), g.t("Sonido", "Sound"), g.t("Sonido y fuego", "Sound and flames")}, tune.bangs, g.t("Explosiones del escape cuando el motor corta.", "The exhaust bangs as the engine cuts."),
               [s](int v) { s->set_bangs(v); });
        choice(g.t("Explosi\xC3\xB3n al cambiar", "Bang on up-shifts"), {g.t("No", "No"), g.t("S\xC3\xAD", "Yes")}, tune.shift_bang, g.t("Al subir un cambio en manual sin soltar el acelerador.", "Shifting up in manual without lifting."),
               [s](int v) { s->set_shift_bang(v != 0); });
        const std::string launch = g.t("Control de largada", "Launch control");
        if (shop_->ecu() == Workshop::Ecu::Fitted) {
            constexpr int kNo = Workshop::kLeastLaunch - 100;
            const int now = std::max(shop_->launch(), kNo);
            out.push_back(bar(launch, now < Workshop::kLeastLaunch ? g.t("No", "No") : commas(now) + " RPM", g.t("Parado: freno, embrague si ten\xC3\xA9s, y el acelerador al final.", "Standing: brake, clutch if you have one, the throttle last."), now, kNo,
                              shop_->rev_limit() / 100 * 100, 100, now == kNo, [s](int v) { s->set_launch(v); }));
        } else {
            const bool sold = shop_->ecu() == Workshop::Ecu::ForSale;
            out.push_back({launch, sold ? g.t("Falta la ECU", "Needs the ECU") : g.t("Sin ECU", "No ECU"),
                           sold ? g.t("Se desbloquea con la mejora de ECU de la tienda de tuning.", "Unlocked by the tune shop's ECU upgrade.") : g.t("Este auto no tiene mejora de ECU.", "There is no ECU upgrade for this car."), {}, {}});
        }
    }

    void figures(GamePage& g) {
        const auto figure = [&](float y, const std::string& name, const std::string& was, const std::string& now) {
            g.text(44, y, 80, 20, name, 0.5f, kText, 3);
            if (was == now) return g.text(118, y, 160, 20, now, 0.62f, kText, 3);
            g.text(118, y, 74, 20, was, 0.56f, kDim, 3), g.sign("right", 190, y + 5, 10), g.text(206, y, 90, 20, now, 0.66f, kGold, 3);
        };
        const auto torque = [](float kgfm) { return std::to_string(int(std::lround(kgfm * 9.80665f))) + " Nm"; };
        g.fill(36, 100, 250, 66, kBar);
        figure(102, g.t("Potencia", "Power"), shop_->power_text(was_.ps), shop_->power_text(will_.ps));
        figure(123, g.t("Par motor", "Torque"), torque(was_.kgfm), torque(will_.kgfm));
        figure(144, g.t("Peso", "Weight"), std::to_string(was_.weight) + " kg", std::to_string(will_.weight) + " kg");
    }

    void tabs(GamePage& g) {
        static constexpr const char* kIcons[kTabs] = {"engine", "turbo", "muffler", "drivetrain"};
        const std::string names[kTabs] = {g.t("Motor", "Engine"), "Turbo", g.t("Preparaci\xC3\xB3n", "Tune"), g.t("Caja y transmisi\xC3\xB3n", "Gearbox and drive")};
        const float w = (kRight - kLeft + 2) / kTabs, y = 178, h = 54;
        for (int i = 0; i < kTabs; ++i) {
            const float x = kLeft + w * float(i);
            g.layer("WheelMakerRoot");
            g.cell(x, y, w - 2, h, i == tab_), g.place(kTabPlace + i, x, y, w - 2, h);
            g.text(x + 54, y + 4, w - 60, h - 8, names[i], i == 3 ? 0.44f : 0.56f, i == tab_ ? kGold : kText, 3);
            g.layer("TuningRoot");
            g.art(std::string("image/gtmode/tuneshop/") + kIcons[i] + ".png", x + 4, y + 4, 46, 46);
        }
        g.layer("WheelMakerRoot");
        g.badge(kLeft + 3, y - 14, "L1"), g.badge(kRight - 22, y - 14, "R1");
    }

    void line(GamePage& g, const Line& l, int i) {
        const float y = kLineTop + kLineStep * float(i), mid = y + kLineH / 2;
        const bool on = i == row_;
        g.cell(kLeft, y, kLineW, kLineH, on), g.place(kLinePlace + i, kLeft, y, kLineW, kLineH);
        g.text(kLeft + 10, y, 160, kLineH, l.name, 0.58f, on ? kGold : kText, 3);
        const menu::Rgba ink = !l.step && !l.press ? kDim : l.own ? kText : kGold, arrow = on ? kGold : kText;
        if (l.along >= 0) {
            g.text(kLeft + 160, y, 82, kLineH, l.value, 0.58f, ink, 5);
            g.sign("left", kBarX - 15, mid - 5, 10), g.sign("right", kBarX + kBarW + 6, mid - 5, 10);
            g.fill(kBarX, mid - 1.5f, kBarW, 3, {30, 14, 6, 230}), g.fill(kBarX, mid - 1.2f, kBarW * l.along, 2.4f, kGold);
            g.sign("thumb", kBarX + kBarW * l.along - 4, mid - 6, 8);
            g.place(kBarPlace + i, kBarX - 4, y, kBarW + 8, kLineH);
            return;
        }
        if (l.step) {
            g.art("image/gt4r/left.png", kLeft + 172, mid - 5, 10, 10, arrow), g.art("image/gt4r/right.png", kLeft + kLineW - 17, mid - 5, 10, 10, arrow);
            g.text(kLeft + 184, y, kLineW - 204, kLineH, l.value, 0.58f, ink, 4);
        } else g.text(kLeft + 170, y, kLineW - 180, kLineH, l.value, 0.58f, ink, 5);
    }

    // The engine's curves: as it was thin and pale, as chosen in gold (power) and white (torque).
    void graph(GamePage& g) {
        const float x = 434, y = kLineTop, w = kRight - x, h = 158;
        g.cell(x, y, w, h, false);
        g.text(x + 8, y + 3, 90, 14, g.t("Potencia", "Power"), 0.42f, kGold, 3), g.text(x + w - 98, y + 3, 90, 14, g.t("Par motor", "Torque"), 0.42f, kText, 5);
        const float gx = x + 8, gy = y + 20, gw = w - 16, gh = h - 40;
        g.fill(gx, gy + gh, gw, 0.8f, kDim);
        for (int i = 0; i < 4; ++i) g.fill(gx, gy + gh * float(i) / 4, gw, 0.4f, {170, 160, 150, 70});
        if (curve_.rpm.size() < 2) return;
        float top = 1000;
        for (const Workshop::Curve* c : {&curve_was_, &curve_}) top = std::max(top, float(c->rev_limit));
        top = std::ceil(top / 1000) * 1000;
        float ps = 1, kgfm = 1;
        for (const Workshop::Curve* c : {&curve_was_, &curve_}) {
            for (float v : c->ps) ps = std::max(ps, v);
            for (float v : c->kgfm) kgfm = std::max(kgfm, v);
        }
        const auto draw = [&](const Workshop::Curve& c, const std::vector<float>& v, float most, float thick, const menu::Rgba& ink) {
            if (c.rpm.size() < 2) return;
            const float end = c.rev_limit > 0 ? std::min(float(c.rev_limit), c.rpm.back()) : c.rpm.back();
            float last = -1;
            constexpr float kStep = 2;
            size_t k = 0;
            for (float px = 0; px < gw; px += kStep) {
                const float rpm = top * px / gw;
                if (rpm < c.rpm.front() || rpm > end) continue;
                while (k + 2 < c.rpm.size() && c.rpm[k + 1] < rpm) ++k;
                const float f = std::clamp((rpm - c.rpm[k]) / std::max(1.0f, c.rpm[k + 1] - c.rpm[k]), 0.0f, 1.0f);
                const float py = gy + gh * (1 - 0.94f * (v[k] + (v[k + 1] - v[k]) * f) / most), from = last < 0 ? py : last;
                g.fill(gx + px, std::min(py, from) - thick / 2, kStep, std::fabs(py - from) + thick, ink);
                last = py;
            }
        };
        if (shop_->changed()) draw(curve_was_, curve_was_.kgfm, kgfm, 0.8f, {214, 214, 214, 90}), draw(curve_was_, curve_was_.ps, ps, 0.8f, {241, 194, 50, 110});
        draw(curve_, curve_.kgfm, kgfm, 1.3f, kText), draw(curve_, curve_.ps, ps, 1.7f, kGold);
        const float limit = gx + gw * std::min(1.0f, float(curve_.rev_limit) / top);
        g.fill(limit - 0.5f, gy, 1, gh, menu::kRed);
        g.text(gx, gy + gh + 3, 40, 14, "0", 0.4f, kDim, 3), g.text(gx + gw - 60, gy + gh + 3, 60, 14, commas(int(top)) + " RPM", 0.4f, kDim, 5);
    }

    void ask_buy() {
        GamePage& g = *g_;
        if (!shop_->changed()) return g.sound("disable"), note_ = g.t("No cambiaste nada.", "Nothing is changed."), void();
        if (shop_->money() < price_) return g.sound("disable"), note_ = g.t("No te alcanzan los cr\xC3\xA9" "ditos.", "Not enough credits."), void();
        g.sound("ok");
        ask_.ask(g.t("Comprar e instalar", "Buy and fit"),
                 {shop_->power_text(was_.ps) + g.t("  pasa a  ", "  becomes  ") + shop_->power_text(will_.ps), g.t("Cuesta ", "It costs ") + commas(price_) + g.t(" cr\xC3\xA9" "ditos.", " credits.")},
                 {{g.t("Comprar", "Buy"), [this] {
                       if (shop_->buy() && bought_) bought_();
                       refresh(), note_ = g_->t("Instalado. \xC2\xA1" "A probarlo!", "Fitted.");
                   }},
                  {g.t("Cancelar", "Cancel"), {}}});
    }

    std::shared_ptr<GamePage> g_;
    std::shared_ptr<Workshop> shop_;
    std::shared_ptr<CarCatalog> cars_;
    GameAsk ask_;
    int tab_ = 0, row_ = 0;
    Workshop::Figures was_, will_;
    Workshop::Curve curve_was_, curve_;
    int price_ = 0;
    std::string note_;
    std::function<void()> bought_;
};

} // namespace

std::unique_ptr<Screen> make_workshop_screen(App& app, menu::Runtime& menus, std::shared_ptr<Workshop> shop) {
    return std::make_unique<WorkshopScreen>(app, menus, std::move(shop));
}
std::unique_ptr<Screen> make_workshop_screen(App& app, menu::Runtime& menus) { return std::make_unique<WorkshopScreen>(app, menus); }

} // namespace gt4r
