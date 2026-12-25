#pragma once

#include <Arduino.h>

typedef struct Accelerometer *AccelerometerRef; // opaque: struct is only defined in accelerometer.cpp

// Which side of the watch is up, from the axis gravity pulls hardest along. The edges are named as in the Watchy
// library, which picks them the same way; which way each one points hasn't been checked on the watch. A new direction
// counts once it has been read for a while (ACCELEROMETER_DIRECTION_HOLD_MS), so bumps don't change it, and reads with no clear axis (about
// 45° between two) keep the last one.
typedef enum {
  ACCELEROMETER_DIRECTION_UNKNOWN, // not read yet, or the read failed
  ACCELEROMETER_DIRECTION_FACE_UP, // lying on its back, screen to the sky
  ACCELEROMETER_DIRECTION_FACE_DOWN,
  ACCELEROMETER_DIRECTION_TOP_EDGE,
  ACCELEROMETER_DIRECTION_BOTTOM_EDGE,
  ACCELEROMETER_DIRECTION_LEFT_EDGE,
  ACCELEROMETER_DIRECTION_RIGHT_EDGE,
} AccelerometerDirection;

// Acceleration in milli-g (1000 = 1 g), on the axes the Watchy library sets up (it remaps the sensor's for the wrist
// tilt): lying face up, z reads about -1000.
typedef struct {
  int16_t x;
  int16_t y;
  int16_t z;
} AccelerometerReading;

typedef struct {
  void (*did_change_steps)(uint32_t steps, void *context);                       // steps since init
  void (*did_change_direction)(AccelerometerDirection direction, void *context); // not for the first read; a little after the turn
  void (*did_tilt)(void *context);                                               // wrist turned to look at the screen
  void (*did_tap)(void *context);        // one tap on the watch, 400 ms after it, once no second one came
  void (*did_double_tap)(void *context); // two taps on the watch at most 400 ms apart, right after the second
} AccelerometerHandlers;

typedef struct {
  AccelerometerHandlers handlers; // any may be NULL
  void *context;                  // passed to the handlers
} AccelerometerOptions;

// The BMA423 accelerometer on I2C (Wire, which the base starts first) at 0x18: reads acceleration and the direction,
// counts steps and detects wrist tilts in the sensor itself, and finds taps in the samples the sensor queues (200 a
// second): a sharp change between two samples is a tap, and two taps within 400 ms make a double tap instead (so a
// single tap is reported 400 ms late). Raises the interrupt pin (ACC_INT_1_PIN), which wakes a sleeping board (power.h),
// only when the watch moves; steps and tilts don't. Blocks while it uploads the sensor's feature config (about 6 KB at 400 kHz, so
// likely a few hundred ms; it logs how long). Handlers run from accelerometer_update. Create only one. Returns NULL if
// the sensor doesn't answer or allocation fails. Owned by the base (base.h).
AccelerometerRef accelerometer_init(AccelerometerOptions options);

// Call on every loop: reads the queued samples every 20 ms and the rest every 100 ms (short I2C reads, a few ms at
// most), and all of it at once when the sensor raises its interrupt pin (the watch moved). Then calls the handlers for what changed since.
// Logs bus errors, FIFO overflows and the pin staying raised after everything was read, at most once a second. Steps, tilts and taps in
// between aren't lost: the sensor queues about 0.85 s of samples, so taps made while a partial refresh blocks the
// loop still count, but the oldest are lost during a full one. Don't call it from the display's busy callback. No-op
// for NULL.
void accelerometer_update(AccelerometerRef accelerometer);

// As of the last read. All 0 for NULL or before the first read.
AccelerometerReading accelerometer_get_reading(AccelerometerRef accelerometer);

// As of the last read. ACCELEROMETER_DIRECTION_UNKNOWN for NULL or before the first read.
AccelerometerDirection accelerometer_get_direction(AccelerometerRef accelerometer);

// Steps since init, as of the last read. 0 for NULL.
uint32_t accelerometer_get_steps(AccelerometerRef accelerometer);

// Whether it has a tap that may yet become a double tap, or a new direction it hasn't read for long enough yet: the
// board shouldn't sleep, or the tap is reported late and the turn missed (nothing wakes it once the watch lies still).
// false for NULL.
bool accelerometer_is_busy(AccelerometerRef accelerometer);

// Low power, for while the board sleeps: the sensor samples at 50 Hz, averaged and duty-cycled, and queues nothing, so
// no taps are found (one pending is dropped); the direction, steps and tilts go on, and moving the watch still raises
// the interrupt pin. Normal: 200 Hz with taps. Starts normal. Switches now, with a few I2C writes (and 1 ms
// back to normal); like accelerometer_update, don't call it from the display's busy callback. No-op for NULL or unchanged.
void accelerometer_set_low_power(AccelerometerRef accelerometer, bool is_low_power);

// I2C reads and writes to the sensor that failed, since boot. 0 for NULL.
uint32_t accelerometer_get_bus_error_count(AccelerometerRef accelerometer);

// Taps and double taps since init (the taps of a double tap don't count as taps). 0 for NULL.
uint32_t accelerometer_get_tap_count(AccelerometerRef accelerometer);
uint32_t accelerometer_get_double_tap_count(AccelerometerRef accelerometer);

// Starts counting from 0 again; did_change_steps runs on the next read if the count wasn't 0. No-op for NULL.
void accelerometer_reset_steps(AccelerometerRef accelerometer);

// Celsius, read now from the sensor's die, so a few degrees above the air when worn. 0 for NULL or if the read fails.
float accelerometer_get_temperature(AccelerometerRef accelerometer);

// For logs, e.g. "face up". NULL for a value that isn't an AccelerometerDirection.
const char *accelerometer_get_direction_name(AccelerometerDirection direction);

void accelerometer_deinit(AccelerometerRef accelerometer);
