#pragma once

#include "../app/base/buttons.h"
#include "../app/base/display.h"

typedef struct Demo *DemoRef; // opaque: struct is only defined in demo.cpp

typedef struct {
  DisplayRef display; // already set up; not owned, must outlive the demo
  ButtonsRef buttons; // whose pressed buttons it shows; not owned, must outlive the demo
} DemoOptions;

// Shows "Watchy" in the middle of the screen and the names of the pressed buttons below it: the ones held down, and
// quick presses since the last update. Names stay for a second after release, or until another press. Draws nothing
// until demo_draw. Returns NULL without a display or buttons, or if allocation fails. Owned by the app (app.h).
DemoRef demo_init(DemoOptions options);

// Call on every loop, after the buttons are updated: reads which are pressed. No-op for NULL.
void demo_update(DemoRef demo);

// Call on every loop; draws only the first time and when the pressed buttons change. Blocks until it's done (about 2 s
// for the first, a full refresh; well under 1 s for the rest, partial ones), then puts the display to sleep; the
// picture stays. No-op for NULL.
void demo_draw(DemoRef demo);

void demo_deinit(DemoRef demo);
