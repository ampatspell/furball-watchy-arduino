#pragma once

#include "base/base.h"

typedef struct App *AppRef; // opaque: struct is only defined in app.cpp

typedef struct {
  BaseRef base; // its display and accelerometer have to be set up already; not owned, must outlive the app
} AppOptions;

// What the watch does, on top of the base: owns the demo. Draws nothing until app_draw.
// Returns NULL without a base or if allocation fails. Owned by the base (base.h).
AppRef app_init(AppOptions options);

// State and input, no drawing. Called by the base on every loop, before app_draw. No-op for NULL.
void app_update(AppRef app);

// Draws what changed since the last call, if anything. Called by the base on every loop. No-op for NULL.
void app_draw(AppRef app);

void app_deinit(AppRef app);
