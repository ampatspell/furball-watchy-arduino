#pragma once

#include "accelerometer.h"
#include "buttons.h"
#include "display.h"
#include "power.h"
#include "vibration.h"

typedef struct Base *BaseRef; // opaque: struct is only defined in base.cpp

// The foundation: sets up Serial, the display and I2C, owns the buttons, the accelerometer, the vibration, the power and the app. Create
// only one; returns NULL if allocation fails. Owned by the sketch (furball-watchy.ino): setup() creates it, and it lives as long as the
// board runs.
BaseRef base_init(void);

// Call from loop(). Updates the buttons, the accelerometer, the vibration and the power, updates and draws the app, then sleeps if
// the power says so (power.h) until something happens. Buttons, taps, tilts and turns keep the board awake. No-op
// for NULL.
void base_loop(BaseRef base);

// The display, set up and ready to draw on before any module is created. Owned by the Watchy library: don't free it.
// NULL for NULL.
DisplayRef base_get_display(BaseRef base);

// Owned by the base. NULL for NULL.
ButtonsRef base_get_buttons(BaseRef base);

// Owned by the base. NULL for NULL, or if the sensor didn't answer at boot; every accelerometer_ function takes NULL.
AccelerometerRef base_get_accelerometer(BaseRef base);

// Owned by the base. NULL for NULL.
VibrationRef base_get_vibration(BaseRef base);

// Owned by the base. NULL for NULL.
PowerRef base_get_power(BaseRef base);

void base_deinit(BaseRef base);
