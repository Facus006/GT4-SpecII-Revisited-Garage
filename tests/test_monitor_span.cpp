// The two-player race on two monitors (settings/monitor_span.h).
#include "test_framework.h"

#include "gt4r/settings/monitor_span.h"

using namespace gt4r::settings;

TEST(monitor_span_stacked) {
    // One above the other, the game on the lower (main) one.
    const std::vector<MonitorRect> d{{0, 0, 1920, 1080}, {0, -1080, 1920, 1080}};
    for (size_t on = 0; on < 2; ++on) {
        const auto s = span_displays(d, on, false);
        CHECK(s.has_value());
        if (!s) return;
        CHECK((s->window == MonitorRect{0, -1080, 1920, 2160}));
        CHECK(s->whole_w == 640 && s->whole_h == 720 && s->pane_w == 640);
        CHECK((s->pane[0] == MonitorRect{0, 0, 640, 360}) && (s->pane[1] == MonitorRect{0, 360, 640, 360}));
    }
    const auto s = span_displays(d, 0, true);
    CHECK(s && (s->pane[0] == MonitorRect{0, 360, 640, 360}) && (s->pane[1] == MonitorRect{0, 0, 640, 360}));
}

TEST(monitor_span_shapes) {
    const auto beside = span_displays({{0, 0, 1920, 1080}, {1920, 0, 1920, 1080}}, 0, false);
    CHECK(beside && beside->whole_w == 1280 && beside->whole_h == 360 && (beside->pane[1] == MonitorRect{640, 0, 640, 360}));
    // A little out of line in the system's settings: both all the same.
    const auto off = span_displays({{0, 0, 1920, 1080}, {60, -1080, 1920, 1080}}, 0, false);
    CHECK(off && (off->window == MonitorRect{0, -1080, 1980, 2160}) && off->whole_w == 660 && off->pane[0].x == 20 && off->pane[1].x == 0);
    // The nearer of two.
    const auto three = span_displays({{0, 0, 1920, 1080}, {3840, 0, 1920, 1080}, {1920, 0, 1920, 1080}}, 0, false);
    CHECK(three && three->window.w == 3840);
    CHECK(!span_displays({{0, 0, 1920, 1080}}, 0, false));
    CHECK(!span_displays({{0, 0, 1920, 1080}, {0, -1440, 2560, 1440}}, 0, false)); // another size
    CHECK(!span_displays({{0, 0, 1920, 1080}, {0, 0, 1920, 1080}}, 0, false));     // mirrored
    CHECK(!span_displays({{0, 0, 1920, 1080}, {1920, 1080, 1920, 1080}}, 0, false)); // corner to corner
    CHECK(!span_displays({}, 0, false));
}
