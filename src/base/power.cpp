#include "power.h"
#include "util.h"
#include <Watchy.h> // the pins (config.h)
#include <driver/gpio.h>
#include <esp_sleep.h>

#define POWER_AWAKE_DELAY_MS 5 // between loops when not sleeping: lets the CPU idle

typedef struct {
  uint8_t pin;
  gpio_int_type_t level; // that wakes the board
  const char *name;      // for the log
} PowerWakePin;

static const PowerWakePin s_wake_pins[] = {
    {MENU_BTN_PIN, GPIO_INTR_LOW_LEVEL, "menu button"},     // buttons pull up and read low when pressed (button.cpp)
    {BACK_BTN_PIN, GPIO_INTR_LOW_LEVEL, "back button"},     // "
    {UP_BTN_PIN, GPIO_INTR_LOW_LEVEL, "up button"},         // "
    {DOWN_BTN_PIN, GPIO_INTR_LOW_LEVEL, "down button"},     // "
    {ACC_INT_1_PIN, GPIO_INTR_HIGH_LEVEL, "accelerometer"}, // accelerometer.cpp sets it up active high
    {USB_DET_PIN, GPIO_INTR_HIGH_LEVEL, "USB"},             // only sleeps without USB, so: plugged in
};

// Which wake pins are active now, e.g. "accelerometer", for the log; "something else" if none still is.
static void prv_get_wake_names(char *text, size_t size) {
  text[0] = '\0';
  for (size_t i = 0; i < sizeof(s_wake_pins) / sizeof(s_wake_pins[0]); i++) {
    int active = s_wake_pins[i].level == GPIO_INTR_HIGH_LEVEL ? HIGH : LOW;
    if (digitalRead(s_wake_pins[i].pin) == active) {
      size_t length = strlen(text);
      snprintf(text + length, size - length, "%s%s", length ? ", " : "", s_wake_pins[i].name);
    }
  }
  if (!text[0]) {
    snprintf(text, size, "something else");
  }
}

struct Power {
  PowerOptions options;
  PowerState state;
  uint32_t active_ms;   // last power_wake, or init
  uint32_t sleeping_ms; // when it went to sleeping
};

static void prv_set_state(PowerRef power, PowerState state) {
  if (state == power->state) {
    return;
  }
  power->state = state;
  if (state == POWER_STATE_SLEEPING) {
    power->sleeping_ms = millis();
  }
  if (power->options.did_change) {
    power->options.did_change(state, power->options.context);
  }
}

PowerRef power_init(PowerOptions options) {
  GUARD_OPTIONS(options.idle_ms > 0, "Power idle_ms must be > 0");
  ALLOC_REF(PowerRef, power);
  power->options = options;
  power->state = POWER_STATE_AWAKE;
  power->active_ms = millis();
  pinMode(USB_DET_PIN, INPUT);
  for (size_t i = 0; i < sizeof(s_wake_pins) / sizeof(s_wake_pins[0]); i++) {
    gpio_num_t pin = (gpio_num_t)s_wake_pins[i].pin;
    gpio_sleep_sel_dis(pin); // keep the pin's pull-up and input while asleep
    gpio_wakeup_enable(pin, s_wake_pins[i].level);
  }
  esp_sleep_enable_gpio_wakeup();
  return power;
}

void power_wake(PowerRef power) {
  if (!power) {
    return;
  }
  power->active_ms = millis();
  prv_set_state(power, POWER_STATE_AWAKE);
}

void power_rest(PowerRef power) {
  if (!power) {
    return;
  }
  prv_set_state(power, POWER_STATE_SLEEPING);
}

void power_update(PowerRef power) {
  if (!power || power->state == POWER_STATE_SLEEPING) {
    return;
  }
  if (millis() - power->active_ms >= power->options.idle_ms) {
    prv_set_state(power, POWER_STATE_SLEEPING);
  }
}

void power_sleep(PowerRef power) {
  if (!power || power->state != POWER_STATE_SLEEPING || power_is_usb_connected(power)) {
    delay(POWER_AWAKE_DELAY_MS);
    return;
  }
  LOG_INFO("Power: light sleep");
  Serial.flush(); // the line goes out before USB stops
  uint32_t start = millis();
  esp_light_sleep_start();
  char names[64];
  prv_get_wake_names(names, sizeof(names));
  LOG_INFO("Power: woke up after %lu ms: %s", (unsigned long)(millis() - start), names);
}

PowerState power_get_state(PowerRef power) {
  return power ? power->state : POWER_STATE_AWAKE;
}

uint32_t power_get_sleeping_ms(PowerRef power) {
  if (!power || power->state != POWER_STATE_SLEEPING) {
    return 0;
  }
  return millis() - power->sleeping_ms;
}

bool power_is_usb_connected(PowerRef power) {
  return power ? digitalRead(USB_DET_PIN) == HIGH : false;
}

const char *power_get_state_name(PowerState state) {
  switch (state) {
  case POWER_STATE_AWAKE:
    return "awake";
  case POWER_STATE_SLEEPING:
    return "sleeping";
  }
  return NULL;
}

void power_deinit(PowerRef power) {
  if (!power) {
    return;
  }
  for (size_t i = 0; i < sizeof(s_wake_pins) / sizeof(s_wake_pins[0]); i++) {
    gpio_wakeup_disable((gpio_num_t)s_wake_pins[i].pin);
  }
  free(power);
}
