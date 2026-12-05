#pragma once

#include "../base/display.h"

typedef struct Sleeping *SleepingRef; // opaque: struct is only defined in sleeping.cpp

typedef struct {
  DisplayRef display; // already set up; not owned, must outlive it
} SleepingOptions;

// Shows that the board sleeps: a black circle with a white border at the top left. Other modules draw it on top of their screen with
// sleeping_overlay; sleeping_draw draws it on its own when nothing else did. Starts hidden. Returns NULL without a display, or if
// allocation fails. Owned by the toy (toy.h).
SleepingRef sleeping_init(SleepingOptions options);

// Shows or hides the circle. On a real change it has to be drawn: by a module's sleeping_overlay, or else by sleeping_draw. No-op for
// NULL.
void sleeping_set_visible(SleepingRef sleeping, bool is_visible);

// False for NULL.
bool sleeping_is_visible(SleepingRef sleeping);

// A DisplayOverlay (display.h), with the sleeping as its context: draws the circle into the buffer if visible, no refresh. Counts as
// drawn.
void sleeping_overlay(DisplayRef display, void *context);

// Call on every loop, after the modules that use sleeping_overlay have drawn: if the circle changed and none of them drew it, draws it
// with a partial refresh of its corner, or, when hidden, paints the corner white (right for the blank screen the base leaves on boot;
// over anything else, have its module redraw instead). Then puts the display to sleep. No-op for NULL.
void sleeping_draw(SleepingRef sleeping);

void sleeping_deinit(SleepingRef sleeping);
