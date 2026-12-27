#pragma once

// The two-player race on two monitors (Settings > Display > Two-player split): which two displays the window covers, where each
// player's picture goes in it. Pure (no window): App::span_monitors applies it.

#include <array>
#include <optional>
#include <vector>

namespace gt4r::settings {

struct MonitorRect {
    int x = 0, y = 0, w = 0, h = 0;
    bool operator==(const MonitorRect&) const = default;
};

struct MonitorSpan {
    MonitorRect window;                 // over both displays (desktop coordinates)
    std::array<MonitorRect, 2> display; // the first player's, the second's
    // The picture in UI units: each player's as a whole screen of the game's (360 tall), and the window's round both.
    int pane_w = 640, pane_h = 360, whole_w = 640, whole_h = 720;
    std::array<MonitorRect, 2> pane; // each player's part, in UI units
};

// The display the game is on (`current`, an index) and the nearest other of its size that lies beside it, above it or below it
// without overlapping it. The first player has the upper one, or the left one; `swapped`: the other. None: no such pair.
std::optional<MonitorSpan> span_displays(const std::vector<MonitorRect>& displays, size_t current, bool swapped);

} // namespace gt4r::settings
