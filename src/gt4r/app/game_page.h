#pragma once

// A page of the app's in the game's own look: Gran Turismo mode's pictures, fonts, header, help line, pointer and cars, read from the
// disc and drawn as the menus are (menu_page_drawer.h, menu_cars.h), without a script. GT Auto's engine shop (screen_workshop.cpp) and
// the 2 Player Battle's pages (screen_battle_car.cpp) are such pages.
//
// Each picture is put together anew: begin(), then layer() and the drawing of menu/auto_panel.h, then render(). Units: the menus'
// 640 x 480 page, in the middle of the app's.

#include "gt4r/app/menu_cars.h"
#include "gt4r/app/menu_page_drawer.h"
#include "gt4r/app/menu_cursor.h"
#include "gt4r/menu/auto_panel.h"
#include "gt4r/menu/project.h"
#include "gt4r/menu/runtime.h"

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace gt4r {

class App;

class GamePage : public menu::AutoPanel {
public:
    GamePage(App& app, menu::Runtime& menus);
    ~GamePage();
    // The one of these menus: shared by the pages opened over one another.
    static std::shared_ptr<GamePage> of(App& app, menu::Runtime& menus);

    bool spanish() const { return es_; }
    std::string t(const char* es, const char* en) const { return es_ ? es : en; }
    menu::Runtime& menus() { return menus_; }
    void sound(const char* name); // the menus' own: "cursor", "ok", "cancel", "disable", "next"

    void begin();
    // What follows takes its pictures from this page of Gran Turismo mode's.
    void layer(const std::string& page);
    // A piece of the disc's layout ("GTAutoRoot/Title") as it is there, put in the layer; null when the disc has none.
    std::shared_ptr<menu::LiveWidget> piece(const std::string& path);
    // GT Auto's ground with the header: the page's title, the car's name, credits (-1 none).
    void ground(const std::string& page, const std::string& title, const std::string& car, s64 credits = -1);
    void help(const std::string& words); // the line under the page
    // An icon as GT Auto's first page has them: the picture's middle and size, its slanted words' middle; `grown` 0..1.
    void icon(const std::string& picture, float x, float y, float w, float h, const std::string& words, float label_x, float label_y, float grown);
    void frame_picture(const std::string& path, float x, float y, float w, float h);
    // A window of the game's: its head and body, dark words on it.
    void window(float x, float y, float w, float h, const std::string& title);
    void dark(float x, float y, float w, float h, const std::string& s, int align); // words on a window
    void button(float x, float y, float w, const std::string& words, bool chosen);
    void chip(float x, float y, float w, float h, const u32* words); // a paint's color chip (on a layer of CarPaintRoot's or GTAutoRoot's)
    std::string words(const std::string& page, const std::string& key) const; // Gran Turismo mode's own, in the game's language
    static constexpr menu::Rgba kInk{24, 22, 28, 255};

    // The car with a settings sheet (0x178 bytes) and the wheels of a WHEEL label ("" its own): as on GT Auto's first page, or side on.
    void car_front(const std::string& label, int paint, const unsigned char* sheet, const std::string& wheel);
    void car_side(const std::string& label, int paint, const unsigned char* sheet, const std::string& wheel, float middle, float ground, float per_meter);

    // The mouse: places drawn this picture, and what it did since the last (read once an update).
    struct Mouse {
        int over = -1, clicked = -1;
        float x = 0, y = 0; // where on the page it clicked
        float wheel = 0;
    };
    Mouse mouse();
    // The pad's key this update, or the mouse's on the page's row of keys (AutoPanel::keys); `speed`: 1, more once a direction is held.
    // The mouse's other doings are left in `at`.
    std::optional<menu::Key> key(Mouse& at, int& speed);
    // The pointer at a place (none: not shown).
    void point(float x, float y, float w, float h, int align = 8) { cursor_.target({x, y, w, h}, align), pointing_ = true; }

    void render(gt3r::Ui& ui);

private:
    const menu::Widget* find(const std::string& path) const;
    void show_car(const std::shared_ptr<menu::LiveWidget>& face, const std::string& label, int paint, const unsigned char* sheet, const std::string& wheel);

    App& app_;
    menu::Runtime& menus_;
    bool es_;
    std::unique_ptr<menu::Project> files_;
    PageDrawer drawer_;
    MenuCars cars_;
    MenuCursor cursor_;
    std::vector<std::shared_ptr<menu::LiveWidget>> layers_;
    std::shared_ptr<menu::LiveWidget> front_, side_, tip_;
    std::string front_car_, side_car_;
    std::vector<Place> drawn_places_;
    bool pointing_ = false;
    u64 last_step_ = 0;
    int held_ = 0;
    u64 frame_ = 0;
};

// A question in a window of the game's, over a page: up to three answers side by side, the first chosen.
class GameAsk {
public:
    struct Answer {
        std::string words;
        std::function<void()> then;
    };
    void ask(std::string title, std::vector<std::string> lines, std::vector<Answer> answers, int chosen = 0) {
        title_ = std::move(title), lines_ = std::move(lines), answers_ = std::move(answers), at_ = chosen, open_ = true;
    }
    bool open() const { return open_; }
    void update(GamePage& g);
    void draw(GamePage& g); // last on the page

private:
    std::string title_;
    std::vector<std::string> lines_;
    std::vector<Answer> answers_;
    int at_ = 0;
    bool open_ = false;
};

// What to do with something, in a window of the game's: a button a line.
class GameMenu {
public:
    void ask(std::string title, std::vector<GameAsk::Answer> lines) { title_ = std::move(title), lines_ = std::move(lines), at_ = 0, open_ = true; }
    bool open() const { return open_; }
    void update(GamePage& g);
    void draw(GamePage& g);

private:
    std::string title_;
    std::vector<GameAsk::Answer> lines_;
    int at_ = 0;
    bool open_ = false;
};

// A list of cars to choose from, in the garage's manner: by maker (none: one list), the car chosen side on. screen_car_list.cpp
struct GameCarList {
    struct Car {
        std::string label, name, maker, value; // value: said at the row's end
        float power = 0;
    };
    std::string title, header, empty; // empty: said when there is none
    std::vector<Car> cars;
    int at = 0;
    bool makers = true;
    std::function<std::optional<menu::CarRecord>(int)> record; // a car's, for its picture
    std::function<void(int)> chosen;                           // and the page closes
    std::function<void(int)> removed;                          // null: none can be; the list is then read anew by `read`
    std::function<std::vector<Car>()> read;
    std::function<std::string(const menu::CarRecord&)> wheel; // its fitted wheel's label
    std::function<std::string(int)> refused;                   // why one cannot be chosen, "" it can
    std::function<std::vector<std::pair<std::string, std::string>>(int)> notes; // lines under the car, and their title
    std::string notes_title;
    // Instead of `chosen`: what can be done with a car (the page stays, the list is read anew; words: why it did not go), its
    // renaming, and another car at the list's head (and the page closes).
    struct Action {
        std::string words;
        std::function<std::string(int)> then;
    };
    std::vector<Action> actions;
    std::function<std::string(int, const std::string&)> renamed;
    std::string fresh_words;
    std::function<void()> fresh;
};
std::unique_ptr<Screen> make_game_car_list(App& app, menu::Runtime& menus, GameCarList list);

} // namespace gt4r
