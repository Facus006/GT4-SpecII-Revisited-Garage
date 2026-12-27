#include "gt4r/menu/auto_panel.h"

#include "gt4r/menu/auto_art.h"
#include "gt4r/menu/runtime.h"

#include <cstdio>

namespace gt4r::menu {

Property property_of(const char* name, const char* type, std::vector<std::string> values) {
    Property p;
    p.name = name, p.type = type, p.values = std::move(values);
    return p;
}
std::string digits(float v) {
    char b[24];
    std::snprintf(b, sizeof b, "%.4g", double(v));
    return b;
}
std::vector<std::string> digits(const Rgba& c) { return {std::to_string(c.r), std::to_string(c.g), std::to_string(c.b), std::to_string(c.a)}; }

LiveWidget& AutoPanel::put(const char* type, float x, float y, float w, float h) {
    auto c = std::make_shared<LiveWidget>();
    c->data.type = type;
    c->data.properties.push_back(property_of("geometry", "rectangle", {digits(x), digits(y), digits(w), digits(h)}));
    panel->append(c);
    return *c;
}

void AutoPanel::sign(const char* name, float x, float y, float size) { art(std::string(kAutoArt) + name + ".png", x, y, size, size); }

void AutoPanel::fill(float x, float y, float w, float h, const Rgba& c) {
    if (w <= 0 || h <= 0) return;
    Property p;
    p.name = "color", p.is_list = true, p.items.push_back(property_of("", "RGBA", digits(c)));
    put("ColorFace", x, y, w, h).data.properties.push_back(std::move(p));
}

void AutoPanel::text(float x, float y, float w, float h, const std::string& s, float scale, const Rgba& c, int align, const char* font, float narrow) {
    auto& p = put("TextFace", x, y, w, h).data.properties;
    p.push_back(property_of("text", "string", {s}));
    p.push_back(property_of("font", "string", {font}));
    p.push_back(property_of("text_color", "RGBA", digits(c)));
    p.push_back(property_of("scale_x", "digit", {digits(scale * narrow)}));
    p.push_back(property_of("scale_y", "digit", {digits(scale)}));
    p.push_back(property_of("align", "digit", {std::to_string(align)}));
    p.push_back(property_of("shadow", "digit", {"1"}));
    p.push_back(property_of("shadow_color", "RGBA", digits(kShade)));
    p.push_back(property_of("adjust_scale", "digit", {"1"}));
}

void AutoPanel::art(const std::string& path, float x, float y, float w, float h, const Rgba& c) {
    auto& p = put("ImageFace", x, y, w, h).data.properties;
    p.push_back(property_of("image_path", "string", {path}));
    Property tint;
    tint.name = "color", tint.is_list = true, tint.items.push_back(property_of("", "RGBA", digits(c)));
    p.push_back(std::move(tint));
}

void AutoPanel::badge(float x, float y, const char* name) {
    fill(x, y, 19, 12, {24, 22, 26, 255});
    text(x, y, 19, 12, name, 0.42f, kText, 4);
}

void AutoPanel::cell(float x, float y, float w, float h, bool chosen) {
    fill(x, y, w, h, chosen ? kChosen : kBar);
    if (!chosen) return;
    constexpr float b = 1.35f;
    fill(x, y, w, b, kGold), fill(x, y + h - b, w, b, kGold), fill(x, y + b, b, h - 2 * b, kGold), fill(x + w - b, y + b, b, h - 2 * b, kGold);
}

void AutoPanel::arrows(float x, float y, float w, float h, const Rgba& c) {
    art(std::string(kAutoArt) + "left.png", x + 7, y + h / 2 - 5, 10, 10, c), art(std::string(kAutoArt) + "right.png", x + w - 17, y + h / 2 - 5, 10, 10, c);
}

void AutoPanel::keys(float y, float h, std::initializer_list<std::pair<const char*, std::string>> list, float x, float step) {
    for (const auto& [name, words] : list) {
        sign(name, x, y + h / 2 - 7, 14);
        text(x + 18, y, step - 20, h, words, 0.56f, kText, 3);
        static constexpr const char* kNames[] = {"cross", "circle", "square", "triangle"};
        for (int i = 0; i < 4; ++i)
            if (std::string(name) == kNames[i]) place(180 + i, x, y, step, h); // (kPlaceKeys)
        x += step;
    }
}

void AutoPanel::title(const std::string& s) {
    text(44, 58, 230, 38, s, 1.22f, kText, 3, "hb_24", 0.82f);
    panel->children.back()->data.properties.push_back(property_of("skew", "digit", {"-14"}));
}

} // namespace gt4r::menu
