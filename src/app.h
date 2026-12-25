#pragma once

#include "base/base.h"

typedef struct App *AppRef; // opaque: struct is only defined in app.cpp

typedef struct {
  BaseRef base; // its display and accelerometer have to be set up already; not owned, must outlive the app
} AppOptions;

// What the watch does, on top of the base: starts with the toy (toy.h); with APP_SHOW_MESSAGES (app.cpp) on, the back button switches to
// the messages (messages.h) and back, stopping the toy. With the messages on screen, up and down go to the previous and the next one. Once
// the board has been sleeping for 1 min (APP_CLEAR_AFTER_MS; the power's timer wakes it for that), goes back to the toy and clears the
// screen white, and sleeps on. While USB charges the battery, shows "Bzz…" in the middle of the blank screen (charging_label.h), not over
// the cat or a message. With APP_SHOW_POWER_LABEL on, shows ON or OFF at the top right on every screen (power_label.h). Owns the toy, the
// messages and the labels. Draws nothing until app_draw. Returns NULL without a base or if allocation fails. Owned by the base.
AppRef app_init(AppOptions options);

// State and input, no drawing. Called by the base on every loop, before app_draw. No-op for NULL.
void app_update(AppRef app);

// Draws what changed since the last call, if anything. Called by the base on every loop. No-op for NULL.
void app_draw(AppRef app);

void app_deinit(AppRef app);
