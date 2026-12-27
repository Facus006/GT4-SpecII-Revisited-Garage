#include "gt4r/menu/wheel_size_shop.h"

#include <algorithm>

namespace gt4r::menu {

namespace {

constexpr int kAuto = 0;

int value(const sim::WheelSize& s, WheelFit::What what, int a) {
    const sim::WheelSize::Axle& x = s.axle[a];
    if (what == WheelFit::Width) return x.width_mm();
    if (what == WheelFit::Rim) return x.rim_10;
    return s.own_profile[size_t(a)] ? x.aspect() : kAuto;
}

} // namespace

void WheelFit::follow(int a) {
    if (now.own_profile[size_t(a)]) return;
    sim::WheelSize::Axle& x = now.axle[a];
    if (x.width_5 == stock.axle[a].width_5 && x.rim_10 == stock.axle[a].rim_10) x.aspect_5 = stock.axle[a].aspect_5;
    else x.keep_diameter(stock.axle[a].diameter_mm());
}

bool WheelFit::step(What what, int a, int by) {
    std::vector<int> sold;
    if (what == Width)
        for (int w = 145; w <= 395; w += 10) sold.push_back(w);
    else if (what == Rim)
        for (int i = 13; i <= 22; ++i) sold.push_back(i * 10);
    else
        for (int p = 20; p <= 80; p += 5) sold.push_back(p);
    if (what == Profile) sold.push_back(kAuto);
    else sold.push_back(value(stock, what, a)), sold.push_back(value(now, what, a));
    std::sort(sold.begin(), sold.end());
    sold.erase(std::unique(sold.begin(), sold.end()), sold.end());
    const int before = value(now, what, a);
    const int at = int(std::lower_bound(sold.begin(), sold.end(), before) - sold.begin());
    int to = std::clamp(at + by, 0, int(sold.size()) - 1);
    sim::WheelSize::Axle& x = now.axle[a];
    // From the automatic profile on: the next to what it gives.
    if (what == Profile && before == kAuto && by > 0)
        to = std::clamp(int(std::upper_bound(sold.begin(), sold.end(), x.aspect()) - sold.begin()) + by - 1, 1, int(sold.size()) - 1);
    if (sold[size_t(to)] == before) return false;
    const int v = sold[size_t(to)];
    if (what == Width) x.width_5 = u8(v / 5);
    else if (what == Rim) x.rim_10 = u8(v);
    else {
        now.own_profile[size_t(a)] = v != kAuto;
        if (v != kAuto) x.aspect_5 = u8(v / 5);
    }
    follow(a);
    return true;
}

int WheelFit::changes() const {
    int n = 0;
    for (int a = 0; a < 2; ++a)
        for (What w : {Width, Profile, Rim}) {
            const int v = value(now, w, a);
            n += v != value(was, w, a) && v != value(stock, w, a);
        }
    return n;
}

std::optional<sim::WheelSize> WheelFit::own() const {
    if (now.axle[0] == stock.axle[0] && now.axle[1] == stock.axle[1]) return std::nullopt;
    return now;
}

std::string rim_text(const sim::WheelSize::Axle& a) {
    std::string r = std::to_string(a.rim_10 / 10);
    if (a.rim_10 % 10) r += "." + std::to_string(a.rim_10 % 10);
    return r;
}

std::string wheel_size_text(const sim::WheelSize::Axle& a) { return std::to_string(a.width_mm()) + "/" + std::to_string(a.aspect()) + " R" + rim_text(a); }

} // namespace gt4r::menu
