#pragma once

// The drawing of GT Auto's pages of ours, in the look of the game's: words in its fonts, bars, chosen cells, signs. Each call puts a
// widget in `panel`, a widget of a menu page (auto_shop.cpp: the game's own page; app/game_page.h: a page the app draws).

#include "gt4r/menu/layout.h"

#include <initializer_list>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace gt4r::menu {

struct LiveWidget;

inline constexpr Rgba kText{214, 214, 214, 255}, kGold{241, 194, 50, 255}, kDim{170, 160, 150, 255}, kShade{0, 0, 0, 153};
inline constexpr Rgba kBar{44, 22, 10, 153}, kChosen{122, 54, 0, 190}, kRed{255, 96, 72, 255};
inline constexpr float kLeft = 22, kRight = 618; // the panel's sides, the page's 640 x 480

Property property_of(const char* name, const char* type, std::vector<std::string> values);
std::string digits(float v);
std::vector<std::string> digits(const Rgba& c);

class AutoPanel {
public:
    std::shared_ptr<LiveWidget> panel;
    LiveWidget& put(const char* type, float x, float y, float w, float h);
    void fill(float x, float y, float w, float h, const Rgba& c);
    void text(float x, float y, float w, float h, const std::string& s, float scale, const Rgba& c, int align, const char* font = "hb_24", float narrow = 1);
    void art(const std::string& path, float x, float y, float w, float h, const Rgba& c = {255, 255, 255, 255});
    void sign(const char* name, float x, float y, float size);
    void badge(float x, float y, const char* name);
    void cell(float x, float y, float w, float h, bool chosen);
    void arrows(float x, float y, float w, float h, const Rgba& c);
    void keys(float y, float h, std::initializer_list<std::pair<const char*, std::string>> list, float x, float step);
    void title(const std::string& s);
    // Places the mouse can be on, in the order drawn (only the app's pages read them).
    struct Place {
        int id;
        float x, y, w, h;
    };
    std::vector<Place> places;
    void place(int id, float x, float y, float w, float h) { places.push_back({id, x, y, w, h}); }
};

} // namespace gt4r::menu
