#include "gt4r/menu/auto_pages.h"

#include "gt4r/menu/auto_art.h"

#include <algorithm>
#include <cmath>

namespace gt4r::menu {

namespace {
std::string signed_mm(int v) { return (v > 0 ? "+" : v < 0 ? "-" : "") + std::to_string(std::abs(v)); }
} // namespace

void CarPlace::fit(float at, float road, float most, float top, float side, int height_mm) {
    const float tall = box[0] + std::max(0.12f, float(height_mm) * 0.001f);
    scale = std::min(most, (road - top) / std::max(tall, 0.5f));
    middle = at, ground = road;
    const float reach = std::max(1.0f, box[2]), back = std::max(1.0f, box[3]);
    scale = std::min({scale, (at - side) / reach, (640 - side - at) / back});
}

// ---------------------------------------------------------------------------------------------
// The wheels
// ---------------------------------------------------------------------------------------------

PageDid WheelPage::key(Key k, int by) {
    switch (k) {
    case Key::Up:
    case Key::Down: {
        const int to = std::clamp(row + (k == Key::Up ? -1 : 1), 0, tabs.empty() ? 2 : 3);
        if (to == row) return PageDid::Nothing;
        row = to;
        return PageDid::Moved;
    }
    case Key::L2:
    case Key::R2:
        if (axle == (k == Key::R2)) return PageDid::Nothing;
        axle = k == Key::R2;
        if (row > 2) row = 2;
        return PageDid::Moved;
    case Key::L1:
    case Key::R1: {
        if (tabs.size() < 2) return PageDid::Nothing;
        const int n = int(tabs.size());
        tab = (tab + (k == Key::L1 ? n - 1 : 1)) % n, wheel = -1, row = 3;
        return PageDid::Moved;
    }
    case Key::Left:
    case Key::Right: {
        const int d = k == Key::Left ? -by : by;
        if (row < 3) {
            if (!fit.step(WheelFit::What(row), axle, d)) return PageDid::Nothing;
        } else {
            const std::vector<std::string>& list = tabs[size_t(tab)].wheels;
            int to = std::clamp(wheel + d, -1, int(list.size()) - 1);
            // (the fitted one is the first cell, not one to buy again)
            while (to >= 0 && to < int(list.size()) && list[size_t(to)] == fitted) to += d > 0 ? 1 : -1;
            if (to == wheel || to >= int(list.size())) return PageDid::Nothing;
            wheel = to;
        }
        return PageDid::Moved;
    }
    case Key::Circle: fit.to_stock(); return PageDid::Set;
    case Key::Square: fit.undo(), wheel = -1; return PageDid::Undone;
    case Key::Accept: return PageDid::Accepted;
    default: return PageDid::Nothing;
    }
}

void WheelPage::draw(AutoPanel& p, bool es) {
    const auto t = [es](const char* a, const char* b) { return std::string(es ? a : b); };
    constexpr float kFrontX = 131, kFrontW = 239, kRearX = 373, kRearW = kRight - kRearX, kRowH = 24, kRow = 26.7f, kTop = 233;
    const float front = kFrontX + kFrontW / 2, rear = kRearX + kRearW / 2;
    stand.fit((front + rear) / 2, 200, (rear - front) / wheelbase, 48, 8, 0);
    const char* const names[3] = {es ? "Ancho" : "Width", es ? "Perfil" : "Profile", es ? "Llanta" : "Rim"};
    for (int a = 0; a < 2; ++a) {
        const float x = a ? kRearX : kFrontX, w = a ? kRearW : kFrontW, mid = x + w / 2;
        const sim::WheelSize::Axle &now = fit.now.axle[a], &sold = fit.stock.axle[a];
        p.fill((a ? stand.rear(wheelbase) : stand.front(wheelbase)) - 0.4f, 202, 0.9f, 7, kText);
        p.badge(x + 2, 214, a ? "R2" : "L2");
        p.text(x + 24, 210, w / 2 - 34, 20, a ? t("TRASERA", "REAR") : t("DELANTERA", "FRONT"), 0.52f, kGold, 5);
        p.text(mid - 6, 210, w / 2 + 4, 20, wheel_size_text(now), 0.66f, kText, 3);
        for (int i = 0; i < 3; ++i) {
            const float y = kTop + kRow * float(i);
            const bool chosen = row == i && axle == a;
            p.cell(x, y, w, kRowH, chosen);
            p.arrows(x, y, w, kRowH, chosen ? kGold : kText);
            p.place(kPlaceCell + a * 10 + i, x, y, w, kRowH);
            std::string v, d;
            if (i == 0) v = std::to_string(now.width_mm()), d = now.width_mm() == sold.width_mm() ? "" : signed_mm(now.width_mm() - sold.width_mm());
            if (i == 1) v = std::to_string(now.aspect()), d = fit.now.own_profile[size_t(a)] ? "" : "AUTO";
            if (i == 2) v = rim_text(now) + "\"", d = now.rim_10 == sold.rim_10 ? "" : (now.rim_10 > sold.rim_10 ? "+" : "-") + digits(std::fabs(float(now.rim_10 - sold.rim_10)) / 10);
            p.text(x, y, w, kRowH, v, 0.68f, kText, 4);
            if (!d.empty()) p.text(x + w - 82, y, 58, kRowH, d, 0.48f, i == 1 ? kDim : kGold, 5);
        }
    }
    for (int i = 0; i < 3; ++i) {
        p.cell(kLeft, kTop + kRow * float(i), 106, kRowH, false);
        p.text(kLeft + 10, kTop + kRow * float(i), 94, kRowH, names[i], 0.66f, row == i ? kGold : kText, 3);
    }
    // The makers: as many as fit, the one shown among them.
    const float tabs_y = 314, tabs_h = 18, tiles_y = 334, tiles_h = 66;
    p.cell(kLeft, tabs_y, kRight - kLeft, tabs_h, false);
    p.badge(kLeft + 5, tabs_y + 3, "L1"), p.badge(kRight - 25, tabs_y + 3, "R1");
    if (!tabs.empty()) {
        const auto width = [&](int i) { return std::max(30.0f, float(tabs[size_t(i)].name.size()) * 7.2f) + 14; };
        const float room = kRight - kLeft - 60;
        int first = 0;
        for (;;) {
            float sum = 0;
            for (int i = first; i <= std::min(tab + 1, int(tabs.size()) - 1); ++i) sum += width(i);
            if (sum <= room || first >= tab) break;
            ++first;
        }
        float x = kLeft + 30;
        for (int i = first; i < int(tabs.size()) && x + width(i) <= kLeft + 30 + room; ++i) {
            p.place(kPlaceTab + i, x, tabs_y, width(i), tabs_h);
            p.text(x, tabs_y, width(i), tabs_h, tabs[size_t(i)].name, 0.5f, i == tab ? kGold : kText, 4);
            if (i == tab) p.fill(x + 6, tabs_y + tabs_h - 2.4f, width(i) - 12, 1.4f, kGold);
            x += width(i);
        }
    }
    // The wheels: the fitted one, then four of the maker's.
    const float step = (kRight - kLeft + 2) / 5;
    const std::vector<std::string> none, &list = tabs.empty() ? none : tabs[size_t(tab)].wheels;
    const int from = std::clamp(wheel - 2, 0, std::max(0, int(list.size()) - 4));
    for (int i = 0; i < 5; ++i) {
        const int at = i == 0 ? -1 : from + i - 1;
        const float x = kLeft + step * float(i);
        const bool chosen = at == wheel && (row == 3 || at >= 0);
        p.cell(x, tiles_y, step - 2, tiles_h, chosen);
        if (at >= int(list.size())) continue;
        p.place(kPlaceTile + at, x, tiles_y, step - 2, tiles_h);
        p.art("image/piece/wheel_mini/" + (at < 0 ? shown : list[size_t(at)]) + ".png", x + (step - 2 - 64) / 2, tiles_y + 1, 64, 64);
        if (i == 0) p.text(x + 4, tiles_y + 1, 60, 12, t("PUESTA", "FITTED"), 0.4f, kGold, 3);
    }
    if (from > 0) p.sign("left", kLeft + step - 6, tiles_y + tiles_h / 2 - 5, 10);
    if (from + 4 < int(list.size())) p.sign("right", kRight - 11, tiles_y + tiles_h / 2 - 5, 10);
    p.cell(kLeft, 403, kRight - kLeft, 23, false);
    p.text(kLeft + 10, 403, 150, 23, cost, 0.66f, kGold, 3);
    p.keys(403, 23, {{"cross", free ? t("Poner", "Fit") : t("Comprar", "Buy")}, {"circle", t("De serie", "Stock")}, {"square", t("Deshacer", "Undo")}, {"triangle", t("Salir", "Leave")}}, 196, 106);
}

std::string WheelPage::help(bool es) const {
    const auto t = [es](const char* a, const char* b) { return std::string(es ? a : b); };
    std::string h;
    const std::string side = axle ? t("traseras", "rear") : t("delanteras", "front");
    if (row == 0) h = t("Ancho de las ruedas ", "Width of the ") + side + t(". Izquierda / derecha para cambiar.", " wheels. Left / right to change.");
    if (row == 1) h = t("Perfil de las ruedas ", "Profile of the ") + side + t(". AUTO conserva el di\xC3\xA1metro de la rueda.", " wheels. AUTO keeps the wheel's diameter.");
    if (row == 2) h = t("Pulgadas de las llantas ", "Diameter of the ") + side + t(". Izquierda / derecha para cambiar.", " rims. Left / right to change.");
    if (row == 3) {
        if (wheel < 0) h = t("La llanta puesta. Izquierda / derecha elige otra; L1 / R1 cambia de marca.", "The fitted wheel. Left / right chooses another; L1 / R1 another maker.");
        else h = name_of ? name_of(tabs[size_t(tab)], size_t(wheel)) : tabs[size_t(tab)].name + "  " + std::to_string(wheel + 1) + " / " + std::to_string(tabs[size_t(tab)].wheels.size());
    }
    return h;
}

// ---------------------------------------------------------------------------------------------
// The mouse on them
// ---------------------------------------------------------------------------------------------

PageDid WheelPage::click(int id, float x) {
    if (id >= kPlaceCell && id < kPlaceCell + 20) {
        axle = (id - kPlaceCell) / 10, row = (id - kPlaceCell) % 10;
        const float left = axle ? 373.0f : 131.0f, wide = axle ? kRight - 373 : 239;
        return x < left + 40 ? key(Key::Left, 1) : x > left + wide - 40 ? key(Key::Right, 1) : PageDid::Moved;
    }
    if (id >= kPlaceTab && id < kPlaceTab + int(tabs.size())) return tab = id - kPlaceTab, wheel = -1, row = 3, PageDid::Moved;
    if (id >= kPlaceTile - 1 && !tabs.empty() && id - kPlaceTile < int(tabs[size_t(tab)].wheels.size()))
        return wheel = id >= kPlaceTile && tabs[size_t(tab)].wheels[size_t(id - kPlaceTile)] == fitted ? -1 : id - kPlaceTile, row = 3, PageDid::Moved;
    return PageDid::Nothing;
}

PageDid HeightPage::click(int id, float x) {
    if (id == kPlaceKit) return row = -1, key(x < 440 ? Key::Left : Key::Right, 1);
    if (id == kPlaceTogether) return key(Key::R1, 1);
    if (!can_set()) return PageDid::Nothing;
    if (id == kPlaceBar || id == kPlaceBar + 1) {
        axle = id - kPlaceBar, row = 0;
        const int to = lo[axle] + int(std::lround(std::clamp((x - bars[axle][0]) / bars[axle][1], 0.0f, 1.0f) * float(hi[axle] - lo[axle])));
        return move(axle, to - now[axle]) ? PageDid::Moved : PageDid::Nothing;
    }
    if (id >= kPlaceQuick && id < kPlaceQuick + 4) {
        row = 1, quick = id - kPlaceQuick;
        for (int a = 0; a < 2; ++a) now[a] = std::clamp(sold[a] - quick * 15, lo[a], hi[a]);
        return PageDid::Moved;
    }
    return PageDid::Nothing;
}

// ---------------------------------------------------------------------------------------------
// The ride height
// ---------------------------------------------------------------------------------------------

bool HeightPage::move(int which, int by) {
    int d[2] = {which == 0 || together ? by : 0, which == 1 || together ? by : 0};
    for (int a = 0; a < 2; ++a) {
        const int can = std::clamp(now[a] + d[a], lo[a], hi[a]) - now[a];
        if (d[a] && std::abs(can) < std::abs(d[a])) {
            d[a] = can;
            if (together) d[1 - a] = std::abs(d[1 - a]) > std::abs(can) ? can : d[1 - a]; // (the two keep their difference)
        }
    }
    now[0] += d[0], now[1] += d[1];
    return d[0] || d[1];
}

PageDid HeightPage::key(Key k, int by) {
    static constexpr int kDown[4] = {0, 15, 30, 45};
    const auto put = [&] {
        for (int a = 0; a < 2; ++a) now[a] = std::clamp(sold[a] - kDown[quick], lo[a], hi[a]);
    };
    switch (k) {
    case Key::Up:
    case Key::Down:
    {
        const int to = std::clamp(row + (k == Key::Down ? 1 : -1), kits.size() > 1 ? -1 : 0, can_set() ? 1 : kits.size() > 1 ? -1 : 0);
        if (to == row) return PageDid::Nothing;
        row = to;
        return PageDid::Moved;
    }
    case Key::L2:
    case Key::R2:
        if (!can_set() || (row == 0 && axle == (k == Key::R2))) return PageDid::Nothing;
        axle = k == Key::R2, row = 0;
        return PageDid::Moved;
    case Key::R1: together = !together; return PageDid::Moved;
    case Key::Left:
    case Key::Right: {
        const int d = k == Key::Left ? -1 : 1;
        if (row < 0) {
            const int to = std::clamp(kit + d, 0, int(kits.size()) - 1);
            if (to == kit) return PageDid::Nothing;
            kit = to;
            return PageDid::Kit;
        }
        if (!can_set()) return PageDid::Nothing;
        if (row == 1) {
            const int to = std::clamp(quick + d, 0, 3);
            if (to == quick) return PageDid::Nothing;
            quick = to, put();
        } else if (!move(axle, d * by)) return PageDid::Nothing;
        return PageDid::Moved;
    }
    case Key::Circle: quick = 0, put(); return PageDid::Set;
    case Key::Square: now[0] = was[0], now[1] = was[1]; return PageDid::Undone;
    case Key::Accept: return PageDid::Accepted;
    default: return PageDid::Nothing;
    }
}

void HeightPage::draw(AutoPanel& p, bool es) {
    const auto t = [es](const char* a, const char* b) { return std::string(es ? a : b); };
    stand.fit(309, 226.7f, 127, kits.size() > 1 ? 84 : 50, 48, std::max(now[0], now[1]));
    p.title("Ride Height");
    if (kits.size() > 1) {
        p.cell(262, 57, kRight - 262, 24, row < 0), p.arrows(262, 57, kRight - 262, 24, row < 0 ? kGold : kText);
        p.text(288, 57, 160, 24, t("Suspensi\xC3\xB3n", "Suspension"), 0.6f, kText, 3), p.text(400, 57, kRight - 430, 24, kits[size_t(kit)], 0.6f, kGold, 5);
        p.place(kPlaceKit, 262, 57, kRight - 262, 24);
    }
    const float ends[2] = {stand.middle - stand.scale * stand.box[2], stand.middle + stand.scale * stand.box[3]};
    p.fill(kLeft, stand.ground + 0.6f, kRight - kLeft, 0.6f, {50, 22, 8, 150});
    static constexpr float kPanelX[2] = {kLeft, 374}, kPanelW = 244, kY = 243.5f, kH = 84;
    for (int a = 0; a < 2; ++a) {
        const float x = kPanelX[a];
        const int diff = now[a] - sold[a];
        // The guides: where the car's flank is as sold (white) and now (gold), up to the car.
        const auto level = [&](int mm) { return stand.ground - stand.scale * (0.47f + float(mm) * 0.001f); };
        const float high = level(sold[a]), here = level(now[a]);
        const float x0 = a ? ends[1] - 3 : kLeft + 2, x1 = a ? kRight - 2 : ends[0] + 3;
        if (diff)
            for (float d = x0; d < x1; d += 5) p.fill(d, high - 0.4f, std::min(3.0f, x1 - d), 0.8f, kText);
        p.fill(x0, here - 0.5f, x1 - x0, 1, kGold);
        const float ax = a ? kRight - 13 : kLeft + 12, mark = std::min(high, here);
        p.fill(ax - 0.5f, here + 3, 1, stand.ground - here - 6, kGold);
        p.art(std::string(kAutoArt) + "up.png", ax - 2.5f, here + 1, 5, 5, kGold), p.art(std::string(kAutoArt) + "down.png", ax - 2.5f, stand.ground - 5.5f, 5, 5, kGold);
        const std::string word = !can_set() ? t("fija", "fixed") : diff ? signed_mm(diff) + " mm" : t("de serie", "stock");
        p.text(a ? kRight - 80 : kLeft + 2, mark - 17, 78, 14, word, 0.46f, kText, a ? 5 : 3);
        // The axle's panel.
        const bool chosen = row == 0 && (together || axle == a);
        p.cell(x, kY, kPanelW, kH, chosen);
        p.badge(x + 9, kY + 5, a ? "R2" : "L2");
        p.text(x + 34, kY + 3, 130, 18, a ? t("Eje trasero", "Rear axle") : t("Eje delantero", "Front axle"), 0.58f, kText, 3);
        p.text(x + kPanelW - 90, kY + 3, 80, 18, word, 0.5f, kGold, 5);
        p.text(x + 40, kY + 20, 96, 28, std::to_string(now[a]), 1.05f, kText, 5);
        p.text(x + 142, kY + 24, 40, 24, "mm", 0.52f, kText, 3);
        const float bar = x + 32, wide = kPanelW - 64, y = kY + 64;
        const auto at = [&](int mm) { return bar + wide * (hi[a] > lo[a] ? float(mm - lo[a]) / float(hi[a] - lo[a]) : 0.5f); };
        if (can_set()) p.fill(bar, y - 1.5f, wide, 3, {30, 14, 6, 230});
        p.place(kPlaceBar + a, bar - 8, y - 14, wide + 16, 28), bars[a][0] = bar, bars[a][1] = wide;
        if (!can_set()) {
            p.text(x, y - 8, kPanelW, 16, t("Esta suspensi\xC3\xB3n no se regula", "This suspension cannot be set"), 0.46f, kDim, 4);
            continue;
        }
        const float m = at(now[a]), q = at(sold[a]);
        p.fill(std::min(m, q), y - 1.2f, std::fabs(m - q), 2.4f, kGold);
        for (int i = 0; i <= 10; ++i) p.fill(bar + wide * float(i) / 10 - 0.3f, y - (i % 5 ? 4.5f : 6.5f), 0.6f, i % 5 ? 3 : 5, kDim);
        p.fill(q - 0.5f, y - 6, 1, 12, kText);
        p.art(std::string(kAutoArt) + "thumb.png", m - 4, y - 6.5f, 8, 12);
        const Rgba c = chosen ? kGold : kText;
        p.art(std::string(kAutoArt) + "left.png", x + 12, y - 5, 10, 10, c), p.art(std::string(kAutoArt) + "right.png", x + kPanelW - 22, y - 5, 10, 10, c);
        p.text(bar - 20, y + 6, 40, 11, std::to_string(lo[a]), 0.38f, kText, 4), p.text(bar + wide - 20, y + 6, 40, 11, std::to_string(hi[a]), 0.38f, kText, 4);
    }
    p.cell(269, kY, 102, kH, false);
    p.text(269, kY + 4, 102, 18, t("Mover juntos", "Move together"), 0.46f, kText, 4);
    p.art(std::string(kAutoArt) + (together ? "chain_on.png" : "chain.png"), 296, kY + 30, 48, 18, together ? kGold : kText);
    p.badge(296, kY + 62, "R1"), p.place(kPlaceTogether, 269, kY, 102, kH);
    p.text(320, kY + 58, 40, 20, together ? t("S\xC3\xAD", "Yes") : "No", 0.5f, together ? kGold : kText, 3);
    p.cell(kLeft, 331, kRight - kLeft, 25, false);
    p.text(kLeft + 10, 331, 200, 25, t("Inclinaci\xC3\xB3n", "Rake"), 0.62f, kText, 3);
    const int rake = now[0] - now[1];
    p.text(kRight - 290, 331, 280, 25, rake == 0 ? t("Nivelado", "Level") : std::to_string(std::abs(rake)) + " mm " + (rake < 0 ? t("m\xC3\xA1s bajo adelante", "lower at the front") : t("m\xC3\xA1s bajo atr\xC3\xA1s", "lower at the rear")),
         0.62f, kGold, 5);
    const char* const words[4] = {es ? "De serie" : "Stock", "-15 mm", "-30 mm", "-45 mm"};
    const float step = (kRight - kLeft + 2) / 4;
    for (int i = 0; i < 4; ++i) {
        const int down = i * 15;
        const bool is = now[0] == std::max(lo[0], sold[0] - down) && now[1] == std::max(lo[1], sold[1] - down) &&
                        (i == 0 || now[0] != std::max(lo[0], sold[0] - down + 15) || now[1] != std::max(lo[1], sold[1] - down + 15));
        p.cell(kLeft + step * float(i), 359, step - 2, 25, row == 1 && quick == i), p.place(kPlaceQuick + i, kLeft + step * float(i), 359, step - 2, 25);
        p.text(kLeft + step * float(i), 359, step - 2, 25, words[i], 0.58f, is ? kGold : kText, 4);
    }
    p.cell(kLeft, 387, kRight - kLeft, 25, false);
    p.keys(387, 25, {{"cross", t("Guardar", "Save")}, {"circle", t("De serie", "Stock")}, {"square", t("Deshacer", "Undo")}, {"triangle", t("Salir", "Leave")}}, kLeft + 12, 142);
}

std::string HeightPage::help(bool es) const {
    const auto t = [es](const char* a, const char* b) { return std::string(es ? a : b); };
    const bool changed = now[0] != was[0] || now[1] != was[1];
    std::string h = row < 0       ? t("Cada etapa es m\xC3\xA1s dura. Las que se regulan dejan elegir la altura.", "Each stage is stiffer. Those that can be set let you choose the height.")
                    : row == 1      ? t("Baja los dos ejes desde la altura de serie.", "Lowers both axles from the stock height.")
                    : together    ? t("Los dos ejes se mueven juntos.", "The two axles move together.")
                    : axle        ? t("Altura del eje trasero. Izquierda / derecha para cambiar.", "The rear axle's height. Left / right to change.")
                                   : t("Altura del eje delantero. Izquierda / derecha para cambiar.", "The front axle's height. Left / right to change.");
    if (changed) h += t(" Sin guardar.", " Not saved.");
    return h;
}


} // namespace gt4r::menu
