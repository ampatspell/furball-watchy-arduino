#include "power.h"
#include "util.h"
#include <Watchy.h> // the pins (config.h)
#include <driver/gpio.h>
#include <esp_sleep.h>

#define POWER_AWAKE_DELAY_MS 5 // between loops when not sleeping: lets the CPU idle

typedef struct {
  uint8_t pin;
  gpio_int_type_t level; // that wakes the board
} PowerWakePin;

static const PowerWakePin s_wake_pins[] = {
    {MENU_BTN_PIN, GPIO_INTR_LOW_LEVEL},   // buttons pull up and read low when pressed (button.cpp)
    {BACK_BTN_PIN, GPIO_INTR_LOW_LEVEL},   // "
    {UP_BTN_PIN, GPIO_INTR_LOW_LEVEL},     // "
    {DOWN_BTN_PIN, GPIO_INTR_LOW_LEVEL},   // "
    {ACC_INT_1_PIN, GPIO_INTR_HIGH_LEVEL}, // accelerometer.cpp sets it up active high
    {USB_DET_PIN, GPIO_INTR_HIGH_LEVEL},   // only sleeps without USB, so: plugged in
};

struct Power {
  PowerOptions options;
  PowerState state;
  uint32_t active_ms; // last power_wake, or init
};

static void prv_set_state(PowerRef power, PowerState state) {
  if (state == power->state) {
    return;
  }
  power->state = state;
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
  esp_light_sleep_start();
}

PowerState power_get_state(PowerRef power) {
  return power ? power->state : POWER_STATE_AWAKE;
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
