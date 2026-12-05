#pragma once

#include "../base/accelerometer.h"
#include "../base/display.h"
#include "../base/power.h"

typedef struct Demo *DemoRef; // opaque: struct is only defined in demo.cpp

typedef struct {
  DisplayRef display;             // already set up; not owned, must outlive the demo
  AccelerometerRef accelerometer; // whose direction and tap counts it shows; NULL shows "no sensor"; not owned, must outlive
                                  // the demo
  PowerRef power;                 // whose state it shows ("awake", "sleeping"); NULL shows none; not owned, must
                                  // outlive the demo
} DemoOptions;

// Shows the direction the watch faces in the middle of the screen, and below it how many taps and double taps the
// accelerometer has seen, and at the bottom whether the board is awake or sleeping. Draws nothing until demo_draw. Returns NULL without
// a display, or if allocation fails. Owned by the app (app.h).
DemoRef demo_init(DemoOptions options);

// Call on every loop, after the accelerometer is updated: reads its direction, tap counts and the power state. No-op for NULL.
void demo_update(DemoRef demo);

// Call on every loop; draws only the first time and when the direction, a tap count or the power state changes, with a partial refresh (the
// base has done the full one on boot). Blocks until it's done (well under 1 s), so a change meanwhile shows on the next draw. Then puts the
// display to sleep; the picture stays. No-op for NULL.
void demo_draw(DemoRef demo);

void demo_deinit(DemoRef demo);
