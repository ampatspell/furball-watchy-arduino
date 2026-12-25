#pragma once

#include "../base/display.h"
#include "../base/power.h"

typedef struct PowerLabel *PowerLabelRef; // opaque: struct is only defined in power_label.cpp

typedef struct {
  DisplayRef display; // already set up; not owned, must outlive the label
  PowerRef power;     // whose state it shows; not owned, must outlive the label
} PowerLabelOptions;

// For debugging: "ON" while the power is awake and "OFF" once it's sleeping (power.h), in white on a black box at the top right. With
// USB plugged in it shows OFF too, though the board doesn't light-sleep then. Other modules draw it on top of their screen with
// power_label_overlay; power_label_draw draws it on its own when nothing else did. Shown from the first power_label_draw. Returns NULL
// without a display or the power, or if allocation fails. Owned by the app (app.h).
PowerLabelRef power_label_init(PowerLabelOptions options);

// Call on every loop, after power_update and before the modules draw: follows the power's state; on a change, the label has to be
// drawn again. No-op for NULL.
void power_label_update(PowerLabelRef label);

// A DisplayOverlay (display.h), with the label as its context: draws the label into the buffer, no refresh. Counts as drawn. No-op for
// a NULL context.
void power_label_overlay(DisplayRef display, void *context);

// Call on every loop, after the modules that use power_label_overlay have drawn: if the label changed and none of them drew it, draws it
// over what the buffer holds with a partial refresh of its corner, then puts the display to sleep. Blocks until it's done. No-op for NULL.
void power_label_draw(PowerLabelRef label);

void power_label_deinit(PowerLabelRef label);
