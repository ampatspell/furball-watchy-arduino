#include "vibration.h"
#include "util.h"
#include <Watchy.h> // the pins (config.h)

static const uint16_t s_short_pulse[] = {50};
static const uint16_t s_long_pulse[] = {400};
static const uint16_t s_double_pulse[] = {50, 100, 50};

struct Vibration {
  VibrationPattern pattern; // the one playing
  bool is_playing;
  uint8_t index;     // the duration playing now: even ones are on
  uint32_t start_ms; // when it started
};

static void prv_set_motor(bool is_on) {
  digitalWrite(VIB_MOTOR_PIN, is_on ? HIGH : LOW);
}

VibrationRef vibration_init(void) {
  ALLOC_REF(VibrationRef, vibration);
  pinMode(VIB_MOTOR_PIN, OUTPUT);
  prv_set_motor(false);
  return vibration;
}

void vibration_play(VibrationRef vibration, VibrationPattern pattern) {
  if (!vibration || !pattern.durations || pattern.count == 0) {
    return;
  }
  vibration->pattern = pattern;
  vibration->is_playing = true;
  vibration->index = 0;
  vibration->start_ms = millis();
  prv_set_motor(true);
}

void vibration_short_pulse(VibrationRef vibration) {
  vibration_play(vibration, VibrationPattern{.durations = s_short_pulse, .count = sizeof(s_short_pulse) / sizeof(s_short_pulse[0])});
}

void vibration_long_pulse(VibrationRef vibration) {
  vibration_play(vibration, VibrationPattern{.durations = s_long_pulse, .count = sizeof(s_long_pulse) / sizeof(s_long_pulse[0])});
}

void vibration_double_pulse(VibrationRef vibration) {
  vibration_play(vibration, VibrationPattern{.durations = s_double_pulse, .count = sizeof(s_double_pulse) / sizeof(s_double_pulse[0])});
}

void vibration_stop(VibrationRef vibration) {
  if (!vibration) {
    return;
  }
  vibration->is_playing = false;
  prv_set_motor(false);
}

bool vibration_is_playing(VibrationRef vibration) {
  return vibration && vibration->is_playing;
}

void vibration_update(VibrationRef vibration) {
  if (!vibration || !vibration->is_playing) {
    return;
  }
  uint32_t now = millis();
  // Each step starts when the one before it should have ended, so a late update doesn't stretch the rest
  while (now - vibration->start_ms >= vibration->pattern.durations[vibration->index]) {
    vibration->start_ms += vibration->pattern.durations[vibration->index];
    vibration->index++;
    if (vibration->index >= vibration->pattern.count) {
      vibration_stop(vibration);
      return;
    }
    prv_set_motor(vibration->index % 2 == 0);
  }
}

void vibration_deinit(VibrationRef vibration) {
  if (!vibration) {
    return;
  }
  prv_set_motor(false);
  free(vibration);
}
