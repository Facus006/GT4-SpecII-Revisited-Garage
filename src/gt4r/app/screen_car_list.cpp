// A list of cars in the game's look (game_page.h GameCarList): whose engine to take (screen_workshop.cpp), the cars kept
// (screen_battle_car.cpp).

#include "gt4r/app/app.h"
#include "gt4r/app/game_page.h"
#include "gt4r/app/name_entry.h"

#include <algorithm>
#include <cmath>
#include <map>

namespace gt4r {

namespace {

using menu::Key;
using menu::kBar;
using menu::kDim;
using menu::kGold;
using menu::kLeft;
using menu::kRight;
using menu::kText;

constexpr int kRows = 12, kRowPlace = 300, kTabPlace = 400, kScrollPlace = 390, kNewPlace = 391;
constexpr float kListW = 330, kRowH = 22.4f;

class CarListScreen : public Screen {
public:
    CarListScreen(App& app, menu::Runtime& menus, GameCarList list) : g_(GamePage::of(app, menus)), list_(std::move(list)) {
        const std::string maker = list_.at >= 0 && size_t(list_.at) < list_.cars.size() ? list_.cars[size_t(list_.at)].maker : std::string();
        makers_.push_back("");
        if (list_.makers)
            for (const auto& c : list_.cars)
                if (!c.maker.empty() && std::find(makers_.begin(), makers_.end(), c.maker) == makers_.end()) makers_.push_back(c.maker);
        std::sort(makers_.begin() + 1, makers_.end());
        if (const auto it = std::find(makers_.begin(), makers_.end(), maker); it != makers_.end()) maker_ = int(it - makers_.begin());
        fill(list_.at);
    }

    void on_event(App&, const SDL_Event& e) override { name_.event(e); }

    void update(App& app, double) override {
        if (stale_ && list_.read) { // (back from a page that may have changed them)
            const int keep = shown_.empty() ? -1 : shown_[size_t(sel_)];
            stale_ = false, list_.cars = list_.read(), pictured_ = resting_ = noted_ = -1, fill(std::min(keep, int(list_.cars.size()) - 1));
        }
        if (name_.is_open()) {
            if (name_.update(app, *g_) == NameEntry::Result::Done) renamed();
            return;
        }
        if (ask_.open()) return ask_.update(*g_);
        if (menu_.open()) return menu_.update(*g_);
        GamePage::Mouse at;
        int speed;
        const auto k = g_->key(at, speed);
        if (at.wheel != 0) first_ = std::clamp(first_ - int(std::lround(at.wheel * 3)), 0, std::max(0, int(shown_.size()) - kRows));
        if (at.clicked == kNewPlace) return fresh(app);
        if (at.clicked >= kTabPlace && at.clicked < kTabPlace + int(makers_.size())) return to_maker(at.clicked - kTabPlace);
        if (at.clicked >= kRowPlace && at.clicked < kRowPlace + kRows) {
            const int row = first_ + at.clicked - kRowPlace;
            if (row == sel_) return take(app);
            if (row < int(shown_.size())) sel_ = row, g_->sound("cursor");
            return;
        }
        if (!k) return;
        switch (*k) {
        case Key::Up: return move(-speed);
        case Key::Down: return move(speed);
        case Key::L2: return move(-kRows);
        case Key::R2: return move(kRows);
        case Key::Left:
        case Key::L1: return to_maker(maker_ - 1);
        case Key::Right:
        case Key::R1: return to_maker(maker_ + 1);
        case Key::Accept: return take(app);
        case Key::Square:
            if (list_.fresh) return fresh(app);
            if (shown_.empty()) return;
            if (!list_.removed) return by_power_ = !by_power_, g_->sound("ok"), fill(shown_[size_t(sel_)]);
            g_->sound("ok");
            return remove();
        case Key::Cancel: return g_->sound("cancel"), app.pop();
        default: return;
        }
    }

    void render(App&, Ui& ui) override {
        GamePage& g = *g_;
        g.begin();
        g.ground("WingShopRoot", "GT Auto", list_.header);
        const float top = makers_.size() > 1 ? 122 : 104;
        g.layer("WheelMakerRoot");
        g.title(list_.title);
        if (makers_.size() > 1) draw_makers();
        for (int i = 0; i < kRows; ++i) {
            const float y = top + kRowH * float(i);
            const int at = first_ + i;
            g.cell(kLeft, y, kListW, kRowH - 2, at == sel_ && at < int(shown_.size()));
            if (at >= int(shown_.size())) continue;
            const GameCarList::Car& c = list_.cars[size_t(shown_[size_t(at)])];
            g.text(kLeft + 10, y, kListW - 92, kRowH - 2, c.name, 0.58f, kText, 3);
            g.text(kLeft + kListW - 80, y, 72, kRowH - 2, c.value, 0.58f, at == sel_ ? kGold : kText, 5);
            g.place(kRowPlace + i, kLeft, y, kListW, kRowH - 2);
        }
        if (const int n = int(shown_.size()); n > kRows) {
            const float all = kRowH * kRows - 2, x = kLeft + kListW + 3;
            g.fill(x, top, 4, all, kBar), g.fill(x, top + all * float(first_) / float(n), 4, all * kRows / float(n), kGold);
        }
        g.cell(kLeft, 403, kRight - kLeft, 23, false);
        const std::string take = !list_.actions.empty() ? g.t("Opciones", "Options") : list_.removed ? g.t("Usar", "Take") : g.t("Elegir", "Choose");
        const std::string other = list_.fresh ? list_.fresh_words : list_.removed ? g.t("Borrar", "Delete") : by_power_ ? g.t("Por nombre", "By name") : g.t("Por potencia", "By power");
        if (shown_.empty() && list_.fresh) g.keys(403, 23, {{"cross", list_.fresh_words}, {"triangle", g.t("Volver", "Back")}}, kLeft + 12, 130);
        else if (shown_.empty()) g.keys(403, 23, {{"triangle", g.t("Volver", "Back")}}, kLeft + 12, 130);
        else g.keys(403, 23, {{"cross", take}, {"square", other}, {"triangle", g.t("Volver", "Back")}}, kLeft + 12, 130);
        if (makers_.size() > 1) g.badge(kRight - 176, 408, "L1"), g.badge(kRight - 153, 408, "R1"), g.text(kRight - 128, 403, 120, 23, g.t("Marca", "Maker"), 0.56f, kText, 3);
        if (shown_.empty()) {
            g.text(kLeft, top + 90, kListW, 24, list_.empty, 0.6f, kText, 4);
        } else draw_car(top);
        if (list_.fresh) {
            const float x = kLeft + kListW + 16, w = kRight - x;
            g.cell(x, 60, w, 28, shown_.empty()), g.text(x, 60, w, 28, "+  " + list_.fresh_words, 0.66f, kGold, 4), g.place(kNewPlace, x, 60, w, 28);
        }
        g.help(!note_.empty() ? note_ : shown_.empty() ? std::string() : list_.cars[size_t(shown_[size_t(sel_)])].name);
        if (menu_.open()) menu_.draw(g);
        if (ask_.open()) ask_.draw(g);
        if (name_.is_open()) name_.draw(g);
        g.render(ui);
    }

private:
    void draw_makers() {
        GamePage& g = *g_;
        const float y = 100, h = 18;
        g.cell(kLeft, y, kRight - kLeft, h, false);
        g.badge(kLeft + 5, y + 3, "L1"), g.badge(kRight - 25, y + 3, "R1");
        const auto name = [&](int i) { return i ? makers_[size_t(i)] : g.t("Todas", "All"); };
        const auto width = [&](int i) { return std::max(30.0f, float(name(i).size()) * 7.2f) + 14; };
        const float room = kRight - kLeft - 60;
        const int n = int(makers_.size());
        // (the chosen one in the middle, as far as the ends let it)
        int first = maker_;
        for (float left = room / 2 - width(maker_) / 2; first > 0 && left >= width(first - 1);) left -= width(--first);
        for (;;) { // no empty end
            float sum = 0;
            for (int i = first; i < n; ++i) sum += width(i);
            if (first == 0 || sum + width(first - 1) > room) break;
            --first;
        }
        float x = kLeft + 30;
        for (int i = first; i < n && x + width(i) <= kLeft + 30 + room; ++i) {
            g.text(x, y, width(i), h, name(i), 0.5f, i == maker_ ? kGold : kText, 4);
            if (i == maker_) g.fill(x + 6, y + h - 2.4f, width(i) - 12, 1.4f, kGold);
            g.place(kTabPlace + i, x, y, width(i), h);
            x += width(i);
        }
    }

    void draw_car(float top) {
        GamePage& g = *g_;
        const int at = shown_[size_t(sel_)];
        // (its picture once the list rests on it: a car is some work to read)
        if (at != pictured_) {
            if (at != resting_) resting_ = at, rested_ = 0;
            else if (++rested_ > 8) picture_ = list_.record(at), pictured_ = at;
        }
        const GameCarList::Car& c = list_.cars[size_t(at)];
        const float x = kLeft + kListW + 16, w = kRight - x;
        if (picture_ && pictured_ >= 0 && size_t(pictured_) < list_.cars.size()) {
            const menu::CarRecord& r = *picture_;
            g.car_side(list_.cars[size_t(pictured_)].label, gt3r::s8(r.active()[0x18]), r.active(), list_.wheel ? list_.wheel(r) : std::string(), x + w / 2, top + 118, 50);
            g.layer("WheelMakerRoot");
        }
        g.cell(x, top + 140, w, 78, false);
        g.text(x + 10, top + 144, w - 20, 22, c.name, 0.6f, kText, 3);
        g.text(x + 10, top + 166, w - 20, 20, c.maker, 0.5f, kDim, 3);
        g.text(x + 10, top + 188, w - 20, 26, c.value, 0.86f, kGold, 5);
        if (!list_.notes || pictured_ != at) return;
        if (noted_ != at) noted_ = at, notes_ = list_.notes(at);
        if (notes_.empty()) return;
        const size_t n = std::min<size_t>(notes_.size(), 3);
        g.cell(x, top + 222, w, 22 + 15 * float(n), false);
        g.text(x + 10, top + 224, w - 20, 16, list_.notes_title, 0.44f, kDim, 3);
        for (size_t i = 0; i < n; ++i) {
            const float y = top + 240 + 15 * float(i);
            g.text(x + 10, y, w - 90, 15, notes_[i].first, 0.46f, kText, 3), g.text(x + w - 80, y, 70, 15, notes_[i].second, 0.5f, kGold, 5);
        }
    }

    void fill(int keep) {
        shown_.clear();
        for (size_t i = 0; i < list_.cars.size(); ++i)
            if (maker_ == 0 || list_.cars[i].maker == makers_[size_t(maker_)]) shown_.push_back(int(i));
        if (list_.makers)
            std::stable_sort(shown_.begin(), shown_.end(), [&](int a, int b) {
                const auto &p = list_.cars[size_t(a)], &q = list_.cars[size_t(b)];
                return by_power_ ? p.power > q.power : p.name < q.name;
            });
        sel_ = 0;
        for (size_t i = 0; i < shown_.size(); ++i)
            if (shown_[i] == keep) sel_ = int(i);
        first_ = std::clamp(sel_ - kRows / 2, 0, std::max(0, int(shown_.size()) - kRows));
    }
    void move(int d) {
        const int to = std::clamp(sel_ + d, 0, std::max(0, int(shown_.size()) - 1));
        if (to == sel_) return;
        sel_ = to, note_.clear(), g_->sound("cursor");
        first_ = std::clamp(first_, sel_ - kRows + 1, sel_);
    }
    void to_maker(int to) {
        const int n = int(makers_.size());
        if (n < 2) return;
        maker_ = (to % n + n) % n, g_->sound("cursor"), fill(-1);
    }
    void take(App& app) {
        if (shown_.empty()) return list_.fresh ? fresh(app) : g_->sound("disable");
        const int at = shown_[size_t(sel_)];
        note_.clear();
        if (list_.refused)
            if (const std::string why = list_.refused(at); !why.empty()) return g_->sound("disable"), ask_.ask(list_.title, {why}, {{g_->t("Aceptar", "OK"), {}}});
        g_->sound("ok");
        if (!list_.actions.empty()) return actions(at);
        const std::function<void(int)> then = list_.chosen; // (this page may go first)
        app.pop();
        then(at);
    }
    void fresh(App& app) {
        g_->sound("ok");
        const std::function<void()> then = list_.fresh;
        app.pop();
        then();
    }
    void actions(int at) {
        std::vector<GameAsk::Answer> lines;
        for (const GameCarList::Action& a : list_.actions)
            lines.push_back({a.words, [this, at, then = a.then] { note_ = then(at), stale_ = true; }});
        if (list_.renamed) lines.push_back({g_->t("Renombrar", "Rename"), [this, at] { name_.open(list_.cars[size_t(at)].name); }});
        if (list_.removed) lines.push_back({g_->t("Borrar", "Delete"), [this] { remove(); }});
        lines.push_back({g_->t("Cancelar", "Cancel"), {}});
        menu_.ask(list_.cars[size_t(at)].name, std::move(lines));
    }
    void remove() {
        ask_.ask(g_->t("Borrar", "Delete"), {g_->t("\xC2\xBF" "Borrar este auto?", "Delete this car?"), list_.cars[size_t(shown_[size_t(sel_)])].name},
                 {{g_->t("Borrar", "Delete"), [this] {
                       list_.removed(shown_[size_t(sel_)]), list_.cars = list_.read(), pictured_ = resting_ = noted_ = -1;
                       fill(std::min(sel_, int(list_.cars.size()) - 1));
                   }},
                  {g_->t("Cancelar", "Cancel"), {}}},
                 1);
    }
    void renamed() {
        std::string name = name_.text();
        while (!name.empty() && name.back() == ' ') name.pop_back();
        while (!name.empty() && name.front() == ' ') name.erase(name.begin());
        note_ = list_.renamed(shown_[size_t(sel_)], name), stale_ = true;
    }

    std::shared_ptr<GamePage> g_;
    GameCarList list_;
    std::vector<std::string> makers_; // the first: all
    std::vector<int> shown_;
    int maker_ = 0, sel_ = 0, first_ = 0;
    bool by_power_ = false;
    int pictured_ = -1, resting_ = -1, rested_ = 0;
    std::optional<menu::CarRecord> picture_;
    int noted_ = -1;
    std::vector<std::pair<std::string, std::string>> notes_;
    std::string note_; // why the last thing asked did not go
    bool stale_ = false;
    GameMenu menu_;
    NameEntry name_;
    GameAsk ask_;
};

} // namespace

std::unique_ptr<Screen> make_game_car_list(App& app, menu::Runtime& menus, GameCarList list) { return std::make_unique<CarListScreen>(app, menus, std::move(list)); }

} // namespace gt4r
