#pragma once

#include "../app/base/display.h"

typedef struct Demo *DemoRef; // opaque: struct is only defined in demo.cpp

typedef struct {
  DisplayRef display; // already set up; not owned, must outlive the demo
} DemoOptions;

// Draws nothing until demo_draw. Returns NULL without a display or if allocation fails. Owned by the app (app.h).
DemoRef demo_init(DemoOptions options);

// Call on every loop; only the first call draws. Clears the screen and writes "Watchy" in the middle, with a full
// refresh. Blocks until it's done (about 2 s), then puts the display to sleep; the picture stays. No-op for NULL.
void demo_draw(DemoRef demo);

void demo_deinit(DemoRef demo);
