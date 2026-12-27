#pragma once

// Arcade's single race with one of the player's kept cars (menu/battle_cars.h): the opponents given his car's power and weight, so
// that the race is won by driving, and how hard they drive by the driving options' level.

#include "gt4r/sim/ai/drivers.h"
#include "gt4r/sim/equipment.h"
#include "gt4r/sim/showroom.h"

namespace gt4r::sim {

// `rival` with the power and the weight of `mine` (their figures as the menus show them; the power by the engine's output factor, the
// weight by its percentage), its final drive longer or shorter as its new power asks. `most_ps`: no rival gets more (0: no limit).
// False when either car has no figures: the rival is left as it was.
bool even_out(db::SpecDb& db, const Program& program, const Showroom& room, const Equipment& mine, Equipment& rival, float most_ps = 0);

// The level of the driving options, -15 .. 15, as the drivers' shares of the event's row (the original's single race, 100 %, lies near the top).
void drive_harder(ai::Pace& pace, int level);

} // namespace gt4r::sim
