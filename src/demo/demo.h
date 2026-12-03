#pragma once

typedef struct Demo *DemoRef; // opaque: struct is only defined in demo.cpp

// Sets up the Watchy's e-paper display; draws nothing until demo_draw. Create only one: the display is shared.
// Returns NULL if allocation fails. Owned by the app (app.h).
DemoRef demo_init(void);

// Clears the screen and writes "Watchy" in the middle, with a full refresh. Blocks until it's done (about 2 s), then
// puts the display to sleep; the picture stays. No-op for NULL.
void demo_draw(DemoRef demo);

void demo_deinit(DemoRef demo);
