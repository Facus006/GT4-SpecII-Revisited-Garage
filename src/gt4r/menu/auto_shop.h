#pragma once

// GT Auto's own pages of ours: the whole wheel shop on one page (each axle's width, profile and rim, and every maker's wheels) and the
// ride height. Both are drawn on the game's own page of the wheels' makers (GTmodeProject::WheelMakerRoot): its background, header,
// help line, fonts and car stay, its buttons give way to a panel built here, and its keys come here first (Runtime::own_keys).
//   - Nothing is paid or kept until Cross; leaving puts the car back as it was.
//   - The ride height is the one of the game's suspension settings (the settings sheet's +0x13C / +0x13E, 5 to 350 mm
//     on both pages): one value for both pages, the race and the pictures. A car whose suspension cannot be set has no button.
// The page's two buttons on GT Auto's first page (the engine shop's, workshop.h, and the suspension's) are put there from here.

#include <memory>

namespace gt4r::menu {

struct GameNatives;

// As the Gran Turismo mode's scripts are read (once each).
void add_auto_shop(GameNatives& n);

} // namespace gt4r::menu
