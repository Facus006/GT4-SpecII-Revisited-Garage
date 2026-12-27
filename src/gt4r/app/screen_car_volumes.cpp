// How loud each kind of a race's sound is (audio/car_volumes.h): Settings > Audio's rows, and a page of them alone over a race's pause.

#include "gt4r/app/app.h"
#include "gt4r/app/page.h"
#include "gt4r/settings/video.h"

namespace gt4r {

void car_volume_rows(App& app, PageRows& rows) {
    using V = audio::CarVolumes;
    App* a = &app;
    const auto set = [a](auto&& change) {
        App::Sound n = a->sound_settings();
        change(n.cars);
        a->set_sound(n);
    };
    const V now = app.sound_settings().cars;
    const bool es = app.game_language() == "ES";
    rows.heading(es ? "Sonidos en carrera: 100% es como los mezcla el juego" : "Sounds in a race: 100% is as the game mixes them");
    for (size_t k = 0; k < V::kKinds; ++k)
        rows.slider(es ? V::kRows[k].es : V::kRows[k].en, now.level[k], 0, V::kRows[k].most, 0.05f, settings::percent, [set, k](float v) { set([&](V& n) { n.level[k] = v; }); });
    if (now != V{}) rows.action(es ? "Volver todo a 100%" : "All back to 100%", "", "", [set] { set([](V& n) { n = V{}; }); });
}

namespace {

class CarVolumesScreen : public Screen {
public:
    void update(App& app, double) override {
        build(app);
        rows_.update(app);
        const MenuInput& m = app.menu();
        if (m.pressed(PadButton::Triangle) || m.pressed(PadButton::Circle) || m.pressed(PadButton::Square)) app.pop();
    }
    void render(App& app, Ui& ui) override {
        const bool es = app.game_language() == "ES";
        page_header(app, ui, es ? "VOL\xC3\x9AMENES" : "VOLUMES", "", es ? "< Volver a la pausa" : "< Back to the pause");
        build(app);
        rows_.render(ui, {20, 28, 600, 17 * 17 + 1});
        ui.footer(rows_.hint() + "  {Triangle}: " + (es ? "volver" : "back"));
    }

private:
    void build(App& app) {
        rows_.rows.clear();
        car_volume_rows(app, rows_);
    }
    PageRows rows_;
};

} // namespace

std::unique_ptr<Screen> make_car_volumes_screen() { return std::make_unique<CarVolumesScreen>(); }

void draw_car_volumes_hint(const App& app, Ui& ui, float y) {
    const std::string hint = Ui::expand_prompts(app.game_language() == "ES" ? "{Square} vol\xC3\xBAmenes" : "{Square} volumes");
    const float w = std::ceil(Ui::text_width(hint)) + 16, x = std::floor((ui.width() - w) / 2);
    ui.fill(x, y, w, 18, Color{0, 0, 0, 150});
    ui.text(x + 8, y + 5, hint, colors::kText);
}

} // namespace gt4r
