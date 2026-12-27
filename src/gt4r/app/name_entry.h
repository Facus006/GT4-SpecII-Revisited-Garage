#pragma once

// A name typed over a page of ours (game_page.h).

#include "gt4r/app/app.h"
#include "gt4r/app/game_page.h"

#include "app/text_keyboard.h"

#include <cmath>
#include <string>
#include <utility>

namespace gt4r {

// The name a car is kept under: a keyboard of the page's, or a real one.
class NameEntry {
public:
    void open(std::string now) {
        text_ = std::move(now), open_ = true, started_ = false, typing_ = false, at_ = 43;
        shift_ = true, typed_ = Result::None;
    }
    bool is_open() const { return open_; }
    using Result = gt3r::TextKeyboard::Result;
    const std::string& text() const { return text_; }

    void event(const SDL_Event& e) {
        if (!open_ || !started_) return;
        if (e.type == SDL_EVENT_TEXT_INPUT) typing_ = true;
        if (e.type == SDL_EVENT_KEY_DOWN && e.key.key != SDLK_UP && e.key.key != SDLK_DOWN && e.key.key != SDLK_LEFT && e.key.key != SDLK_RIGHT) typing_ = true;
        if (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) typing_ = false;
        if (const Result r = gt3r::text_field_event(e, text_, false); r != Result::None) typed_ = r;
    }
    Result update(App& app, GamePage& g) {
        if (!started_) {
            started_ = true, window_ = SDL_GetRenderWindow(app.renderer());
            gt3r::start_text_input(window_, true);
            return Result::None; // (the press that opened it is not its first key)
        }
        Result r = std::exchange(typed_, Result::None);
        GamePage::Mouse at;
        int speed;
        const auto k = g.key(at, speed);
        if (at.over >= 500 && at.over < 500 + kKeys) at_ = at.over - 500;
        if (at.clicked >= 500 && at.clicked < 500 + kKeys) r = press(at.clicked - 500, g);
        else if (k && !typing_ && r == Result::None) switch (*k) {
            case menu::Key::Left: move(-1, 0, g); break;
            case menu::Key::Right: move(1, 0, g); break;
            case menu::Key::Up: move(0, -1, g); break;
            case menu::Key::Down: move(0, 1, g); break;
            case menu::Key::Accept: r = press(at_, g); break;
            case menu::Key::Square: erase(), g.sound("cancel"); break;
            case menu::Key::Start: r = Result::Done; break;
            case menu::Key::Cancel:
            case menu::Key::Circle: r = Result::Cancel; break;
            default: break;
            }
        while (text_.size() > 40) erase();
        if (r == Result::None) return r;
        if (r == Result::Done && text_.find_first_not_of(' ') == std::string::npos) return g.sound("disable"), Result::None;
        g.sound(r == Result::Done ? "ok" : "cancel");
        open_ = false;
        gt3r::stop_text_input(window_);
        return r;
    }
    void draw(GamePage& g) {
        constexpr float w = 440, h = 236, x = (640 - w) / 2, y = 104;
        g.window(x, y, w, h, g.t("Nombre del auto", "The car's name"));
        g.fill(x + 16, y + 32, w - 32, 26, {238, 236, 242, 255});
        g.dark(x + 24, y + 32, w - 48, 26, text_ + "_", 3);
        for (int i = 0; i < kKeys; ++i) {
            const Cap c = cap(i);
            const float kx = x + 20 + c.x * 40, ky = y + 70 + float(c.row) * 30, kw = c.w * 40 - 4;
            const bool on = i == at_ && !typing_;
            g.fill(kx, ky, kw, 26, on ? menu::Rgba{214, 150, 46, 255} : menu::Rgba{150, 148, 160, 255});
            g.fill(kx + 1, ky + 1, kw - 2, 12, on ? menu::Rgba{236, 184, 86, 255} : menu::Rgba{196, 194, 204, 255});
            g.dark(kx, ky, kw, 25, c.words(g, shift_), 4);
            g.place(500 + i, kx, ky, kw, 26);
            if (on) g.point(kx, ky, kw, 26);
        }
    }

private:
    static constexpr int kKeys = 44; // four rows of ten, then the long ones
    struct Cap {
        int row = 0;
        float x = 0, w = 1;
        std::string c, big;
        int what = 0; // 0 a sign, 1 shift, 2 space, 3 delete, 4 done
        std::string words(const GamePage& g, bool shift) const {
            switch (what) {
            case 1: return g.t("May\xC3\xBAs", "Shift");
            case 2: return g.t("Espacio", "Space");
            case 3: return g.t("Borrar", "Delete");
            case 4: return g.t("Guardar", "Keep");
            default: return shift ? big : c;
            }
        }
    };
    static Cap cap(int i) {
        static constexpr const char* kSmall[4] = {"1234567890", "qwertyuiop", "asdfghjkl'", "zxcvbnm-.+"};
        static constexpr const char* kBig[4] = {"1234567890", "QWERTYUIOP", "ASDFGHJKL'", "ZXCVBNM-.+"};
        if (i < 40) return {i / 10, float(i % 10), 1, std::string(1, kSmall[i / 10][i % 10]), std::string(1, kBig[i / 10][i % 10]), 0};
        static constexpr float kX[4] = {5.0f, 0, 2, 7.4f}, kW[4] = {2.4f, 2, 3, 2.6f};
        static constexpr int kWhat[4] = {3, 1, 2, 4};
        return {4, kX[i - 40], kW[i - 40], "", "", kWhat[i - 40]};
    }
    void erase() {
        while (!text_.empty() && (static_cast<unsigned char>(text_.back()) & 0xC0) == 0x80) text_.pop_back();
        if (!text_.empty()) text_.pop_back();
    }
    Result press(int i, GamePage& g) {
        const Cap c = cap(i);
        at_ = i, typing_ = false;
        if (c.what == 4) return Result::Done;
        if (c.what == 1) shift_ = !shift_;
        else if (c.what == 2) text_ += ' ', shift_ = true;
        else if (c.what == 3) erase();
        else text_ += shift_ ? c.big : c.c, shift_ = false;
        return g.sound("ok"), Result::None;
    }
    void move(int dx, int dy, GamePage& g) {
        const Cap now = cap(at_);
        const float mid = now.x + now.w / 2;
        int best = -1;
        float least = 1e9f;
        for (int i = 0; i < kKeys; ++i) {
            const Cap c = cap(i);
            const float m = c.x + c.w / 2;
            if (dx ? c.row != now.row || (m - mid) * float(dx) <= 0.01f : c.row != now.row + dy) continue;
            if (const float d = std::fabs(m - mid); d < least) least = d, best = i;
        }
        if (best >= 0) at_ = best, g.sound("cursor");
    }

    std::string text_;
    bool open_ = false, started_ = false, typing_ = false, shift_ = true;
    int at_ = 0;
    Result typed_ = Result::None;
    SDL_Window* window_ = nullptr;
};

} // namespace gt4r
