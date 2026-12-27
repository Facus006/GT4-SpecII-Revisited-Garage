#pragma once

// Ours: the launch control of an engine with the ECU upgrade (EngineTune::launch_100): a second rev limit for the start, taken on by
// the pedals' order. The car standing: the brake held, the clutch pressed (when the driver has one bound), then the throttle; the
// engine stays on the launch's limit until the brake is let go (with a clutch of his own: until he lets that out). The throttle before
// the brake, or no brake at all, revs to the engine's own limit as ever.

#include "gt4r/base/types.h"

namespace gt4r::sim {

struct Launch {
    enum State : u8 { Off, Braked, Ready, On }; // Ready: only the throttle is missing
    int rpm = 0; // 0: the car has none
    State state = Off;

    // A step's pedals, 0 .. 1; `own_clutch`: the clutch is the driver's (its pedal `clutch`, 1 pressed home).
    void step(bool standing, float brake, float throttle, bool own_clutch, float clutch) {
        if (!rpm || !standing) return void(state = Off);
        const bool pressed = !own_clutch || clutch > 0.7f;
        if (state == On) {
            const bool held = own_clutch ? clutch > 0.4f : brake > 0.2f;
            if (!held) state = Off;
            else if (throttle < 0.1f) state = brake > 0.2f ? Ready : Off;
            return;
        }
        if (brake < 0.2f) return void(state = Off);
        if (state == Off && brake > 0.3f && throttle < 0.1f) state = Braked;
        if (state == Braked && pressed) state = Ready;
        if (state == Ready && !pressed) state = Braked;
        if (state == Braked && throttle > 0.3f) state = Off;
        if (state == Ready && throttle > 0.3f) state = On;
    }
};

} // namespace gt4r::sim
