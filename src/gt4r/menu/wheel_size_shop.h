#pragma once

// The wheels' size at GT Auto: what the wheel page (auto_shop.h) changes. Each axle has its own width, profile and rim; a profile left
// to itself (automatic) keeps the diameter the car came with. sim/wheel_size.h keeps the result in the car's settings sheets.

#include "gt4r/sim/wheel_size.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace gt4r::menu {

constexpr std::string_view kOwnHelp = "gt4r:"; // starts a tool tip's key that is the help's words themselves (the projects have no text for it)

struct WheelFit {
    enum What { Width, Profile, Rim, kWhats };
    sim::WheelSize stock; // the tires' own
    sim::WheelSize was;   // as bought before
    sim::WheelSize now;   // as chosen

    WheelFit() = default;
    WheelFit(const sim::WheelSize& tires, const std::optional<sim::WheelSize>& bought) : stock(tires), was(bought.value_or(tires)), now(was) {}
    // The value `by` places further among those sold (mm, percent, tenths of an inch; the car's own is one of them; a profile's first is
    // the automatic); false at the end.
    bool step(What what, int axle, int by);
    void to_stock() { now = stock; }
    void undo() { now = was; }
    // How many values differ from those bought before, but for one put back to the car's own and a profile that follows by itself.
    int changes() const;
    bool changed() const { return !(now == was); }
    // What the record keeps: none for the tires' own.
    std::optional<sim::WheelSize> own() const;

private:
    void follow(int axle);
};
std::string rim_text(const sim::WheelSize::Axle& a);        // "17", "17.5"
std::string wheel_size_text(const sim::WheelSize::Axle& a); // "225/45 R17"

} // namespace gt4r::menu
