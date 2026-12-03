#pragma once

#include "buttons.h"
#include "display.h"

typedef struct App *AppRef; // opaque: struct is only defined in app.cpp

// Owns every other module. Create only one; returns NULL if allocation fails.
// Owned by the sketch (watchy.ino): setup() creates it, and it lives as long as the board runs.
AppRef app_init(void);

// Call from loop(). Drives modules that need time. No-op for NULL.
void app_loop(AppRef app);

// The display, set up and ready to draw on before any module is created. Owned by the Watchy library: don't free it.
// NULL for NULL.
DisplayRef app_get_display(AppRef app);

// Owned by the app. NULL for NULL.
ButtonsRef app_get_buttons(AppRef app);

void app_deinit(AppRef app);
