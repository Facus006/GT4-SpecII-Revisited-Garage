#include "gt4r/settings/monitor_span.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace gt4r::settings {

std::optional<MonitorSpan> span_displays(const std::vector<MonitorRect>& displays, size_t current, bool swapped) {
    if (current >= displays.size()) return std::nullopt;
    const MonitorRect a = displays[current];
    if (a.w <= 0 || a.h <= 0) return std::nullopt;
    const MonitorRect* other = nullptr;
    long nearest = 0;
    for (size_t i = 0; i < displays.size(); ++i) {
        const MonitorRect& b = displays[i];
        if (i == current || b.w != a.w || b.h != a.h) continue;
        const long dx = std::abs(long(b.x) - a.x), dy = std::abs(long(b.y) - a.y);
        if (dx < a.w && dy < a.h) continue; // (mirrored, or one over the other)
        // Above each other or side by side, not corner to corner: a window over both would be mostly outside them.
        if (dx > a.w / 4 && dy > a.h / 4) continue;
        const long far = dx + dy;
        if (!other || far < nearest) other = &b, nearest = far;
    }
    if (!other) return std::nullopt;
    MonitorSpan s;
    s.display = {a, *other};
    const bool stacked = std::abs(a.y - other->y) >= a.h;
    if (stacked ? other->y < a.y : other->x < a.x) std::swap(s.display[0], s.display[1]);
    if (swapped) std::swap(s.display[0], s.display[1]);
    s.window.x = std::min(a.x, other->x), s.window.y = std::min(a.y, other->y);
    s.window.w = std::max(a.x, other->x) + a.w - s.window.x, s.window.h = std::max(a.y, other->y) + a.h - s.window.y;
    const double k = 360.0 / a.h; // UI units a pixel
    const auto units = [k](int pixels) { return int(std::lround(pixels * k)); };
    s.pane_w = units(a.w), s.pane_h = 360;
    s.whole_w = units(s.window.w), s.whole_h = units(s.window.h);
    for (size_t i = 0; i < 2; ++i) s.pane[i] = {units(s.display[i].x - s.window.x), units(s.display[i].y - s.window.y), s.pane_w, s.pane_h};
    return s;
}

} // namespace gt4r::settings
