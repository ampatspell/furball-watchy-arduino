#pragma once

#include "base/base.h"

typedef struct App *AppRef; // opaque: struct is only defined in app.cpp

typedef struct {
  BaseRef base; // its display and accelerometer have to be set up already; not owned, must outlive the app
} AppOptions;

// What the watch does, on top of the base. Once the watch has been face down, turning it face up plays the cat (cat.h), vibrates for 2 s
// from its last few frames on, then shows the message (message.h) and sends the board to sleep. Turning it face down stops whatever plays,
// so the next face up starts over. While the board sleeps, shows a circle at the top left (sleeping.h). Owns the cat, the message and the
// sleeping. Draws nothing until app_draw. Returns NULL without a base or if allocation fails. Owned by the base.
AppRef app_init(AppOptions options);

// State and input, no drawing. Called by the base on every loop, before app_draw. No-op for NULL.
void app_update(AppRef app);

// Draws what changed since the last call, if anything. Called by the base on every loop. No-op for NULL.
void app_draw(AppRef app);

void app_deinit(AppRef app);
