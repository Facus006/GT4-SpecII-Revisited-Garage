#pragma once

// GT Auto's wheel page and suspension page of ours: what is chosen, what the keys and the mouse do to it, how it is drawn. The car, the
// money and the record are the owner's (auto_shop.cpp in Gran Turismo mode, app/screen_battle_car.cpp in the 2 Player Battle).

#include "gt4r/menu/auto_panel.h"
#include "gt4r/menu/runtime.h"
#include "gt4r/menu/wheel_size_shop.h"

#include <array>
#include <functional>
#include <string>
#include <vector>

namespace gt4r::menu {

// What a key did: Set and Undone put the values back to the car's own or to those it came with; Kit chose another suspension.
enum class PageDid { Nothing, Moved, Set, Undone, Kit, Accepted };

// The car side on: the wheels' middle and the road on the page, units a meter.
struct CarPlace {
    std::array<float, 4> box{1.3f, 1.7f, 2.1f, 2.1f};
    float middle = 320, ground = 200, scale = 100;
    float front(float wheelbase) const { return middle - scale * wheelbase / 2; }
    float rear(float wheelbase) const { return middle + scale * wheelbase / 2; }
    // At most `most` units a meter, no higher than `top` and between the sides.
    void fit(float at, float road, float most, float top, float side, int height_mm);
};

struct WheelPage {
    struct Tab {
        std::string name;
        std::vector<std::string> wheels; // WHEEL labels
        int price = 500;
        bool used = false;
    };
    WheelFit fit;
    std::vector<Tab> tabs;
    std::string fitted, shown; // the wheel on the car: its label ("" its own), and whose picture is shown for it
    int row = 0, axle = 0, tab = 0, wheel = -1; // wheel: in the tab's list, -1 the fitted one
    bool free = false;
    float wheelbase = 2.6f;
    CarPlace stand;
    std::string cost; // said at the bottom
    std::function<std::string(const Tab&, size_t)> name_of;

    std::string chosen() const { return wheel >= 0 ? tabs[size_t(tab)].wheels[size_t(wheel)] : std::string(); }
    bool changed() const { return fit.changed() || wheel >= 0; }
    PageDid key(Key k, int by);
    PageDid click(int id, float x);
    void draw(AutoPanel& p, bool es);
    std::string help(bool es) const;
};

struct HeightPage {
    int lo[2] = {}, hi[2] = {}, sold[2] = {};
    int was[2] = {}, now[2] = {};
    int row = 0, axle = 0, quick = 0; // row -1: the kits
    bool together = false;
    std::vector<std::string> kits; // the suspensions to choose from, none in the shop
    int kit = 0;
    CarPlace stand;

    bool can_set() const { return lo[0] < hi[0]; }
    PageDid key(Key k, int by);
    PageDid click(int id, float x);
    void draw(AutoPanel& p, bool es);
    std::string help(bool es) const;

private:
    bool move(int which, int by);
    float bars[2][2] = {{0, 1}, {0, 1}};
};

// Places the mouse is over (AutoPanel::place).
enum : int { kPlaceCell = 100, kPlaceTab = 140, kPlaceKit = 160, kPlaceTogether, kPlaceBar = 164, kPlaceQuick = 170, kPlaceKeys = 180, kPlaceTile = 1000 };

} // namespace gt4r::menu
