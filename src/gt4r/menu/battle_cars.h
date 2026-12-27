#pragma once

// Arcade's 2 Player Battle with cars of its own: a car picked for a player is built (engine, turbo, gearbox, drivetrain, wheels,
// suspension) before the race, for nothing, and may be kept under a name in "My cars".
//   - Built cars are copies: neither the saved game nor its garage is touched. A garage car picked is copied as well.
//   - They are the page's MCarGarage objects (main::game.car_garage / car_garage_2p), so the page shows them and the race takes them as
//     it takes a garage car (RaceRequest::garage_cars, `built`: with the tires and aids chosen on the page).
//   - My cars: battle_cars.dat in the data folder.
// The page (ArcadeProject::SplitRoot) gets its buttons here; the pages over it: app/screen_battle_car.cpp.
//
// The rest of Arcade has them too (arcade_cars.cpp): "My cars" in the mode selection's free place, where a new one is picked on the
// game's own makers' and showroom pages, built and kept; and a button of the makers' page to race one in a single race or a time trial.

#include "gt4r/menu/game.h"
#include "gt4r/menu/auto_pages.h"
#include "gt4r/menu/wheel_size_shop.h"
#include "gt4r/script/vm.h"

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace gt4r::menu {

struct CarHandle;
struct GameNatives;
struct LiveWidget;
enum class Key;
class Runtime;
class Workshop;

// A car being built.
class CarBuild {
public:
    CarBuild(GameNatives& n, std::string car, const CarRecord& record);

    const std::string& car() const { return car_; }
    CarRecord record;
    CarRecord first; // as it came
    bool changed() const { return record.bytes != first.bytes; }
    int paint() const;
    struct Figures {
        float ps = 0, kgfm = 0;
        int weight = 0;
    };
    const Figures& figures(); // (worked out again when the record changed)
    std::shared_ptr<Workshop> workshop();

    // The wheels and the suspension as GT Auto's pages show them (auto_pages.h), and what was chosen there put on the car.
    WheelPage wheel_page();
    void put(const WheelPage& p);
    HeightPage height_page();
    void put(const HeightPage& p);

    // The wheels' sizes, front 0 and rear 1.
    bool has_sizes() const { return has_sizes_; }
    WheelFit fit;
    void step_size(WheelFit::What what, int axle, int by);
    // The rims: the wheels' makers' lists; brand -1: the car's own.
    struct Brand {
        std::string name;
        std::vector<std::string> wheels;
    };
    const std::vector<Brand>& brands() const { return *brands_; }
    int brand = -1, wheel = 0;
    void set_wheel(int brand, int wheel);
    std::string wheel_label() const; // "" : the car's own

    // The paints of the car as the game's shops give them, the wings (WING labels, "" none; empty: the car takes none) and the
    // weight reduction's stages (0: none; 1: no stage for this car).
    struct Paint {
        std::string name;
        std::array<u32, 4> chip{}; // a color chip's words
    };
    const std::vector<Paint>& paints() const { return paints_; }
    void set_paint(int i);
    const std::vector<std::string>& wings() const { return wings_; }
    std::string wing() const;
    void set_wing(const std::string& label);
    int weights() const { return int(light_.size()) + 1; }
    int weight() const; // the stage fitted, 0 none
    void set_weight(int stage);

    // The kinds of tires that fit the car (0 .. 10), in order.
    const std::vector<int>& tires() const { return tires_; }

    // The suspension kits of the car (0: as sold) and the ride height, mm.
    int suspensions() const { return int(kits_.size()); }
    int suspension() const;
    void set_suspension(int i);
    bool height_can_set() const;
    int height(int axle) const;
    void set_height(int axle, int mm);

private:
    void read();
    GameNatives& n_;
    std::string car_;
    bool has_sizes_ = false;
    u64 sold_wheel_[5] = {};
    std::vector<std::pair<u64, int>> kits_;
    std::vector<int> tires_;
    std::vector<Paint> paints_;
    std::vector<std::string> wings_;
    std::vector<std::pair<u64, int>> light_;
    std::shared_ptr<std::vector<Brand>> brands_;
    Figures figures_;
    CarRecord figured_;
    bool figured_once_ = false;
};

// How a player drives his car: the page's own choices, which a kept car brings along.
struct BattleDrive {
    bool manual = false;
    int aids = 0;  // 0 none, 1 TCS, 2 TCS and ASM
    int tire = -1; // the tires' kind (0 .. 10: N1-3, S1-3, R1-5), -1 those the car has
};

class BattleCars {
public:
    explicit BattleCars(GameNatives& n);

    // Whose car: a player of the battle (0, 1), the single race's or time trial's, the one being built for My cars.
    static constexpr int kSolo = 2, kOwn = 3, kWho = 4;

    // The app's side: a page asked for, once.
    struct Ask {
        enum Page { Build, Mine } page = Build;
        int player = 0;
    };
    std::optional<Ask> take_asked() { return std::exchange(asked_, std::nullopt); }
    void ask(Ask::Page page, int player) { asked_ = Ask{page, player}; }
    std::unique_ptr<CarBuild> build(int player);                               // the player's car; null: none
    std::unique_ptr<CarBuild> build(const std::string& car, const CarRecord& record); // null: the disc has no such car
    void use(int player, const std::string& car, const CarRecord& record);     // the player's car from now on, and the page shows it
    std::string name(int player) const { return name_[size_t(player)]; }       // it was kept under
    void sound(const char* name);                                              // the menus' own
    void set_name(int player, std::string name) { name_[size_t(player)] = std::move(name); }

    BattleDrive drive(int player) const;
    void set_drive(int player, const BattleDrive& d);

    // My cars.
    struct Kept {
        std::string name, car;
        CarRecord record;
        BattleDrive drive;
        float ps = 0;
        bool here = true; // the disc (and its mods) has the car
    };
    const std::vector<Kept>& mine();
    bool keep(const std::string& name, const std::string& car, const CarRecord& record, const BattleDrive& drive); // one of the same name is replaced
    bool forget(size_t i);
    bool rename(size_t i, const std::string& name); // false: another has it, or it cannot be written
    int duplicate(size_t i);                        // the copy's place, -1 when it cannot be
    int find(const std::string& name);

    // The best laps of the time trial with a kept car, by its name: kept apart from the game's course records.
    struct Lap {
        std::string name, course;
        u32 ms = 0;
        std::string disc;
    };
    void lap(const std::string& course, u32 ms); // the car racing now
    std::vector<Lap> laps(const std::string& name); // the newest first
    std::string course_name(const std::string& label) const;

    // Arcade (arcade_cars.cpp).
    void start_new();                                  // the game's own pages for a new car, then its building
    std::string refused(const std::string& car) const; // why it cannot race what was chosen, "" it can
    void race(const Kept& k);                          // in the single race or the time trial: the driving options next
    struct Racing {
        std::string car;
        CarRecord record;
        bool even = true; // the opponents with its power and weight
    };
    const Racing* racing() const { return solo_ ? &racing_ : nullptr; }

    std::string power_text(float ps) const;
    std::string wheel_label(const CarRecord& r) const; // its fitted wheel's WHEEL label, "" its own

    // The menus' side.
    bool key(Key k);           // the directions among the page's buttons, whatever their places (true: taken)
    void add_to_page();        // once a script is read
    void add_to_arcade();
    bool built(size_t player); // as the race is asked for: whether the player's car is one of ours

private:
    struct Player {
        std::shared_ptr<CarHandle> car;
        BattleDrive drive; // as the last race had it
    };
    script::Value object(int player) const; // main::game.car_garage(_2p)
    void set_object(int player, script::Value v);
    void took_page();                       // the page as its script left it: new cars found, our words
    void entering();
    void words();
    bool save();
    void load();
    std::string tag() const;
    std::string t(const char* es, const char* en) const;

    GameNatives& n_;
    void picked(const std::string& car, const CarRecord& record); // the new car, on the game's page
    void go(const char* page);                                    // of Arcade's
    LiveWidget* arcade(const char* page) const;
    std::string times_path() const;
    void load_laps();
    void save_laps();

    std::array<Player, kWho> player_;
    std::array<std::string, kWho> name_;
    std::optional<Ask> asked_;
    std::weak_ptr<LiveWidget> page_;
    std::vector<Kept> kept_;
    std::vector<std::vector<u8>> others_; // another disc's, kept as they are
    bool loaded_ = false, raced_ = false;
    bool making_ = false, solo_ = false, even_ = true;
    Racing racing_;
    std::optional<Ask> then_; // asked once the mode selection is back
    script::Value was_car_, was_color_;
    std::vector<Lap> laps_;
    bool laps_loaded_ = false;
};
std::shared_ptr<BattleCars> make_battle_cars(GameNatives& n);

} // namespace gt4r::menu
