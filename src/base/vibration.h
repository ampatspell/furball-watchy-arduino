#pragma once

#include <Arduino.h>

typedef struct Vibration *VibrationRef; // opaque: struct is only defined in vibration.cpp

typedef struct {
  const uint16_t *durations; // ms: on, off, on, off, ... (starts on); not copied, has to outlive the play (a static const)
  uint8_t count;             // how many durations; > 0
} VibrationPattern;

// The vibration motor (VIB_MOTOR_PIN, on when high). Plays patterns without blocking: vibration_update turns it on and off on time.
// Create only one. Returns NULL if allocation fails. Owned by the base (base.h).
VibrationRef vibration_init(void);

// Plays the pattern from its start, in place of what plays now. No-op for NULL or a pattern without durations.
void vibration_play(VibrationRef vibration, VibrationPattern pattern);

// One short buzz (50 ms). No-op for NULL.
void vibration_short_pulse(VibrationRef vibration);

// One long buzz (400 ms). No-op for NULL.
void vibration_long_pulse(VibrationRef vibration);

// Two short buzzes. No-op for NULL.
void vibration_double_pulse(VibrationRef vibration);

// Stops it at once: the motor goes off. No-op for NULL.
void vibration_stop(VibrationRef vibration);

// True while a pattern plays: the board shouldn't light-sleep, or the motor stays as it is until the next wake. False for NULL.
bool vibration_is_playing(VibrationRef vibration);

// Call often: base_loop does, and the display's busy callback (base.cpp) while a refresh blocks the loop, so a buzz doesn't last as long
// as the refresh. Moves on through the pattern and turns the motor off after it. No-op for NULL.
void vibration_update(VibrationRef vibration);

void vibration_deinit(VibrationRef vibration);
