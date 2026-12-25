#pragma once

#include "../base/display.h"

typedef struct ChargingLabel *ChargingLabelRef; // opaque: struct is only defined in charging_label.cpp

typedef struct {
  DisplayRef display; // already set up; not owned, must outlive the label
} ChargingLabelOptions;

// "Bzz…" in black in the middle of a blank white screen, for while USB charges the battery; hidden until
// charging_label_set_visible. Only for the blank screen: taking it away paints its box white. Modules that draw a screen draw it on top
// with charging_label_overlay; charging_label_draw shows it, or takes it away, when nothing else was drawn. Returns NULL without a display,
// or if allocation fails. Owned by the app (app.h).
ChargingLabelRef charging_label_init(ChargingLabelOptions options);

// Shows it or takes it away at the next charging_label_overlay or charging_label_draw. Hide it before another screen is drawn over the
// blank one. No-op for NULL.
void charging_label_set_visible(ChargingLabelRef label, bool is_visible);

// A DisplayOverlay (display.h), with the label as its context: draws the label into the buffer if it's visible, no refresh. Counts as
// drawn, also if it's hidden: the module that calls it has to have drawn the whole screen again. No-op for a NULL context.
void charging_label_overlay(DisplayRef display, void *context);

// Call on every loop, after the modules that use charging_label_overlay have drawn: if the label changed and none of them drew since,
// shows it or takes it away with a partial refresh of its box, then puts the display to sleep. Blocks until it's done. No-op for NULL.
void charging_label_draw(ChargingLabelRef label);

void charging_label_deinit(ChargingLabelRef label);
