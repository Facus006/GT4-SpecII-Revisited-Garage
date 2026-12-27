#pragma once

// GT Auto's engine shop: the car driven takes the engine, the turbine kit, the gearbox and the drivetrain of any car of the disc.
// The parts are the database's rows the tune shops' are; the garage record holds them as it holds a part bought there, so the
// saves stay the game's own. Its page: app/screen_workshop.cpp; its button on GT Auto's page: add_workshop_to_gt_auto.

#include "formats/tex1.h"
#include "gt4r/menu/game.h"
#include "gt4r/sim/wheel_size.h"

#include <array>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace gt4r::menu {

struct Database;

class Workshop {
public:
    enum Kind { Engine, Turbo, Gearbox, Drive, kKinds };
    struct Option {
        u64 code = ~u64(0);
        int category = 0;
    };
    struct Figures {
        float ps = 0, kgfm = 0;
        int weight = 0;
    };

    Workshop(Database& d, GameState& s); // (the car driven must have its record)
    // A car of its own, no garage's (battle_cars.h): nothing costs anything and the ECU upgrade comes with the launch control.
    Workshop(Database& d, GameState& s, std::string car, CarRecord* own);
    bool free() const { return own_ != nullptr; }

    const std::string& car() const { return car_; }
    const CarRecord& now() const { return now_; }            // the car as chosen
    std::string wheel_label() const;                         // its fitted wheel's WHEEL label, "" its own
    std::optional<CarRecord> as_sold(const std::string& car); // another car, for its picture
    // The car a kind's part is taken from, and whether a car has any to give.
    const std::string& donor(Kind k) const { return donor_[k]; }
    bool gives(Kind k, const std::string& car);
    // Another donor: its part as sold, for a turbo its strongest kit. An engine brings what feeds it (turbine kit, compressor,
    // intercooler) as its car is sold.
    void take(Kind k, const std::string& car);
    // The donor's parts of the kind and the one chosen (-1: the car has another, or none).
    const std::vector<Option>& options(Kind k);
    int chosen(Kind k);
    void choose(Kind k, int option);
    void stock(); // the engine, its parts, the gearbox and the drivetrain the car was sold with
    // Whether the chosen drivetrain drives: 0 FR, 1 FF, 2 4WD, 3 MR, 4 RR; -1 unknown.
    int drive_layout();

    // The engine's tune (wheel_size.h EngineTune) and its output, percent of the engine's own.
    static constexpr int kLeastPower = 50, kMostPower = 500, kPowerStep = 5;
    sim::EngineTune tune() const { return sim::OwnSetup::read(now_.active()).tune; }
    int own_rev_limit();            // rpm, without a tune
    int rev_limit() { return tune().rev_100 ? tune().rev_100 * 100 : own_rev_limit(); }
    void set_rev_limit(int rpm);
    void set_drop(int rpm);
    void set_bangs(int kind);
    void set_shift_bang(bool on);
    // The launch control (sim/launch.h), rpm, 0 none: with the ECU upgrade the tune shops sell, if they have one for the car.
    static constexpr int kLeastLaunch = 1500;
    enum class Ecu { None, ForSale, Fitted };
    Ecu ecu();
    int launch() const { return tune().launch_100 * 100; }
    void set_launch(int rpm);
    int power() const;
    void set_power(int percent);
    int turbo_stage();              // of the turbine kit fitted (0: none or as sold)

    bool changed() const;
    int price(); // of what differs from the car's now
    Figures before(), after();
    // The engine's power and torque over its speeds, as the car is now and as chosen.
    struct Curve {
        std::vector<float> rpm, ps, kgfm;
        int rev_limit = 0;
    };
    Curve curve_before(), curve_after();
    // Pays and fits; false when the money is short.
    bool buy();
    s64 money() const { return state_.money; }
    std::string power_text(float ps) const; // in the player's unit

private:
    u64 part(const CarRecord& r, int type) const;
    u64 sold(const std::string& car, int type);
    Figures figures(const CarRecord& r);
    Curve curve(const CarRecord& r);
    CarRecord& record() const;
    const std::vector<std::pair<u64, int>>& parts(const std::string& car);
    std::string owner(Kind k);
    void set_tune(const sim::EngineTune& t);
    int engine_output() const; // the engine row's own output factor, per mille

    Database& d_;
    GameState& state_;
    CarRecord* own_ = nullptr;
    std::string car_;
    CarRecord now_;
    std::array<std::string, kKinds> donor_;
    std::array<std::vector<Option>, kKinds> options_;
    std::map<std::string, std::vector<std::pair<u64, int>>> parts_;
    std::map<std::string, std::array<signed char, kKinds>> gives_;
    std::map<std::string, std::array<u64, 32>> sold_; // by the part's type
};

} // namespace gt4r::menu
