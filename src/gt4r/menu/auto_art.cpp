#include "gt4r/menu/auto_art.h"

#include "gt4r/menu/auto_icons.h"

#include "formats/png_reader.h"
#include "gt4r/base/types.h"

#include <algorithm>
#include <cmath>

namespace gt4r::menu {

namespace {

using gt3r::Tex1;
struct Ink {
    float r = 1, g = 1, b = 1, a = 0;
};

// A picture w x h from a drawing over (-1..1) both ways, each pixel the mean of 4 x 4 samples. `mark` in the unseen corner: the menus
// know a picture by some of its pixels (app/menu_image_key.h).
template <class Draw> Tex1::Image drawn(u32 w, u32 h, u32 mark, const Draw& draw) {
    Tex1::Image out{w, h, std::vector<u32>(size_t(w) * h)};
    for (u32 y = 0; y < h; ++y)
        for (u32 x = 0; x < w; ++x) {
            Ink sum{0, 0, 0, 0};
            for (int k = 0; k < 16; ++k) {
                const Ink i = draw((float(x) + 0.125f + 0.25f * float(k & 3)) / float(w) * 2 - 1, (float(y) + 0.125f + 0.25f * float(k >> 2)) / float(h) * 2 - 1);
                sum.r += i.r * i.a, sum.g += i.g * i.a, sum.b += i.b * i.a, sum.a += i.a;
            }
            const auto byte = [](float v) { return u32(std::lround(std::clamp(v, 0.0f, 1.0f) * 255)); };
            if (sum.a > 0) out.rgba[size_t(y) * w + x] = byte(sum.a / 16) << 24 | byte(sum.b / sum.a) << 16 | byte(sum.g / sum.a) << 8 | byte(sum.r / sum.a);
        }
    out.rgba[0] = mark;
    return out;
}

// How far (x, y) lies outside a box of half sizes (w, h) rounded by r.
float box(float x, float y, float w, float h, float r) {
    const float dx = std::fabs(x) - (w - r), dy = std::fabs(y) - (h - r);
    return std::hypot(std::max(dx, 0.0f), std::max(dy, 0.0f)) + std::min(std::max(dx, dy), 0.0f) - r;
}
float line(float x, float y, float x0, float y0, float x1, float y1) {
    const float t = std::clamp(((x - x0) * (x1 - x0) + (y - y0) * (y1 - y0)) / ((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0)), 0.0f, 1.0f);
    return std::hypot(x - x0 - t * (x1 - x0), y - y0 - t * (y1 - y0));
}

// One of the pad's four signs on its dark button.
Tex1::Image sign(u32 mark, Ink color, float (*distance)(float, float)) {
    return drawn(72, 72, mark, [&](float x, float y) {
        if (std::hypot(x, y) > 0.96f) return Ink{};
        if (distance(x, y) < 0.085f) return color;
        return Ink{0.09f, 0.09f, 0.11f, 1};
    });
}

} // namespace

std::optional<Tex1::Image> auto_art(std::string_view path) {
    const size_t at = path.find(kAutoArt);
    if (at == std::string_view::npos) return std::nullopt;
    std::string_view name = path.substr(at + kAutoArt.size());
    if (name.size() > 4 && name.substr(name.size() - 4) == ".png") name.remove_suffix(4);
    if (name == "engine" || name == "suspension") {
        const gt3r::PngImage p = name == "engine" ? gt3r::decode_png(ByteSpan(kEngineIconPng, sizeof kEngineIconPng))
                                                  : gt3r::decode_png(ByteSpan(kSuspensionIconPng, sizeof kSuspensionIconPng));
        return Tex1::Image{p.width, p.height, p.rgba};
    }
    const auto solid = [](bool in) { return Ink{1, 1, 1, in ? 1.0f : 0.0f}; };
    if (name == "right") return drawn(48, 48, 1, [&](float x, float y) { return solid(x > -0.8f && std::fabs(y) < (0.8f - x) * 0.55f); });
    if (name == "left") return drawn(48, 48, 2, [&](float x, float y) { return solid(x < 0.8f && std::fabs(y) < (0.8f + x) * 0.55f); });
    if (name == "up") return drawn(48, 48, 3, [&](float x, float y) { return solid(y < 0.9f && std::fabs(x) < (0.9f + y) * 0.45f); });
    if (name == "down") return drawn(48, 48, 4, [&](float x, float y) { return solid(y > -0.9f && std::fabs(x) < (0.9f - y) * 0.45f); });
    if (name == "thumb")
        return drawn(48, 72, 5, [&](float x, float y) {
            const bool in = std::fabs(x) < 0.86f && y > -0.92f && y < 0.94f - std::max(0.0f, std::fabs(x)) * 0.75f;
            const bool core = std::fabs(x) < 0.66f && y > -0.78f && y < 0.72f - std::fabs(x) * 0.75f;
            return core ? Ink{0.95f, 0.95f, 0.95f, 1} : in ? Ink{0.16f, 0.09f, 0.05f, 1} : Ink{};
        });
    if (name == "chain" || name == "chain_on") {
        const bool on = name == "chain_on";
        return drawn(192, 72, on ? 6 : 7, [&](float x, float y) {
            const float px = x * 96, py = y * 36, off = on ? 32.0f : 46.0f;
            const auto ring = [&](float cx) { return std::fabs(box(px - cx, py, 40, 24, 24)) < 5.0f; };
            return solid(ring(-off) || ring(off));
        });
    }
    if (name == "mycars") // Arcade's mode selection: a car in its garage, in the manner of the game's own signs beside it
        return drawn(344, 184, 12, [](float nx, float ny) {
            const float x = nx * 86, y = ny * 46 + 46; // (its button's 172 x 92, x from the middle)
            const auto shape = [](float px, float py) {
                const float ax = std::fabs(px);
                float d = std::min(line(ax, py, 0, 14, 43, 32), line(ax, py, 38, 32, 38, 78)) - 3.0f; // the roof and the walls
                const float wide = 13 + (py - 41) * 0.55f;
                d = std::min(d, std::max(std::fabs(py - 48) - 7, ax - wide)); // the cabin
                d = std::min(d, box(px, py - 62, 26, 9, 5));                 // the body
                d = std::min(d, box(ax - 19, py - 73, 5, 6, 2));             // the wheels
                const float glass = std::max(std::fabs(py - 48.5f) - 4.0f, ax - (wide - 4.0f));
                const float lamps = std::hypot(ax - 18, py - 60) - 3.4f, grille = box(px, py - 65, 9, 1.7f, 1.2f);
                return std::max(d, -std::min({glass, lamps, grille}));
            };
            const float card = box(x, y - 47, 64, 42, 6);
            if (card > 0) return Ink{};
            if (shape(x, y) < 0) return Ink{0.84f, 0.84f, 0.84f, 1};
            const float shade = std::clamp(1 - shape(x - 1.6f, y - 1.8f) / 3.2f, 0.0f, 1.0f) * 0.42f;
            const bool frame = card > -4;
            const float a = frame ? 0.62f : 0.55f + shade * 0.45f, k = 1 - shade;
            return frame ? Ink{0.27f, 0.32f, 0.37f, a} : Ink{0.42f * k, 0.52f * k, 0.60f * k, a};
        });
    if (name == "weight") // GT Auto's weight reduction: a scale's weight of steel, lit from the upper left
        return drawn(192, 192, 13, [](float x, float y) {
            const float half = 0.5f + (y + 0.25f) * 0.26f;
            const bool body = y > -0.25f && y < 0.82f && std::fabs(x) < half && box(x, y - 0.285f, 0.78f, 0.535f, 0.08f) < 0;
            const float ring = std::fabs(std::hypot(x, (y + 0.47f) * 1.05f) - 0.25f);
            if (!body && ring > 0.085f) {
                const float sx = x - 0.07f, sy = y - 0.07f;
                const bool cast = (sy > -0.25f && sy < 0.84f && std::fabs(sx) < 0.5f + (sy + 0.25f) * 0.26f) || std::fabs(std::hypot(sx, (sy + 0.47f) * 1.05f) - 0.25f) < 0.085f;
                return cast ? Ink{0, 0, 0, 0.4f} : Ink{};
            }
            if (!body) {
                const float up = 0.45f + 0.4f * (1 - ring / 0.085f) - 0.25f * (x + y + 0.47f);
                return Ink{up, up, up * 1.03f, 1};
            }
            float v = 0.62f - 0.30f * (x / half) - 0.18f * (y - 0.28f);
            if (y < -0.19f) v += 0.22f; // (its upper edge catches the light)
            const auto stroke = [&](float x0, float y0, float x1, float y1) { return line(x, y, x0, y0, x1, y1) < 0.05f; };
            const bool k = stroke(-0.36f, 0.10f, -0.36f, 0.50f) || stroke(-0.10f, 0.10f, -0.34f, 0.32f) || stroke(-0.24f, 0.26f, -0.08f, 0.50f);
            const float gx = x - 0.24f, gy = y - 0.30f, r = std::hypot(gx, gy);
            const bool g = (std::fabs(r - 0.18f) < 0.05f && !(gx > 0.02f && gy < 0.0f && gy > -0.13f)) || (std::fabs(gy) < 0.045f && gx > 0.0f && gx < 0.2f);
            if (k || g) return Ink{0.85f, 0.18f, 0.12f, 1};
            return Ink{v, v, v * 1.04f, 1};
        });
    if (name == "cross")
        return sign(8, {0.55f, 0.68f, 0.95f, 1}, [](float x, float y) { return std::min(line(x, y, -0.4f, -0.4f, 0.4f, 0.4f), line(x, y, -0.4f, 0.4f, 0.4f, -0.4f)); });
    if (name == "triangle")
        return sign(9, {0.35f, 0.82f, 0.66f, 1}, [](float x, float y) {
            return std::min({line(x, y, 0, -0.52f, 0.48f, 0.34f), line(x, y, 0.48f, 0.34f, -0.48f, 0.34f), line(x, y, -0.48f, 0.34f, 0, -0.52f)});
        });
    if (name == "square") return sign(10, {0.88f, 0.58f, 0.78f, 1}, [](float x, float y) { return std::fabs(box(x, y, 0.42f, 0.42f, 0.02f)); });
    if (name == "circle") return sign(11, {0.93f, 0.42f, 0.4f, 1}, [](float x, float y) { return std::fabs(std::hypot(x, y) - 0.48f); });
    return std::nullopt;
}

} // namespace gt4r::menu
