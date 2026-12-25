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

#define POWER_WAKE_PIN_COUNT (sizeof(s_wake_pins) / sizeof(s_wake_pins[0]))

struct Power {
  PowerOptions options;
  PowerState state;
  uint32_t active_ms;    // last power_wake, or init
  uint32_t sleeping_ms;  // when it went to sleeping
  bool is_usb_connected; // as of the last update
  uint32_t sleep_count;
  uint32_t wake_counts[POWER_WAKE_PIN_COUNT]; // by the pins active after the wake; a wake can count for more than one
  bool has_timer;
  uint32_t timer_ms;         // when it's due, in millis
  uint32_t timer_wake_count; // the timer was due
  uint32_t other_wake_count; // none of them was active any more
};

// Counts the wake by the pins that are active now.
static void prv_count_wake(PowerRef power) {
  if (esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_TIMER) {
    power->timer_wake_count++;
    return;
  }
  bool did_count = false;
  for (size_t i = 0; i < POWER_WAKE_PIN_COUNT; i++) {
    int active = s_wake_pins[i].level == GPIO_INTR_HIGH_LEVEL ? HIGH : LOW;
    if (digitalRead(s_wake_pins[i].pin) == active) {
      power->wake_counts[i]++;
      did_count = true;
    }
  }
  if (!did_count) {
    power->other_wake_count++;
  }
}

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
  power->is_usb_connected = power_is_usb_connected(power);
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
  if (!power) {
    return;
  }
  bool is_usb_connected = power_is_usb_connected(power);
  if (is_usb_connected != power->is_usb_connected) {
    power->is_usb_connected = is_usb_connected;
    LOG_INFO("Power: USB %s", is_usb_connected ? "connected" : "disconnected");
  }
  if (power->state == POWER_STATE_SLEEPING) {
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
  if (power->has_timer) {
    int32_t timer_in_ms = (int32_t)(power->timer_ms - millis());
    if (timer_in_ms <= 0) {
      delay(POWER_AWAKE_DELAY_MS); // due: the loop runs again for it
      return;
    }
    esp_sleep_enable_timer_wakeup((uint64_t)timer_in_ms * 1000); // us
  } else {
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_TIMER);
  }
  power->sleep_count++;
  esp_light_sleep_start(); // no log: moving the watch wakes it, often while worn; power_format_wakes counts them
  prv_count_wake(power);
}

void power_set_timer(PowerRef power, uint32_t ms) {
  if (!power) {
    return;
  }
  power->has_timer = ms > 0;
  power->timer_ms = millis() + ms;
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

uint32_t power_get_battery_mv(PowerRef power) {
  if (!power) {
    return 0;
  }
  return (uint32_t)(analogReadMilliVolts(BATT_ADC_PIN) * ADC_VOLTAGE_DIVIDER);
}

void power_format_wakes(PowerRef power, char *text, size_t size) {
  if (!text || size == 0) {
    return;
  }
  text[0] = '\0';
  if (!power) {
    return;
  }
  int length = snprintf(text, size, "%lu sleeps, woken by", (unsigned long)power->sleep_count);
  for (size_t i = 0; i < POWER_WAKE_PIN_COUNT && length > 0 && (size_t)length < size; i++) {
    if (power->wake_counts[i]) {
      length += snprintf(text + length, size - length, " %s %lu,", s_wake_pins[i].name, (unsigned long)power->wake_counts[i]);
    }
  }
  if (length > 0 && (size_t)length < size) {
    snprintf(text + length, size - length, " timer %lu, other %lu", (unsigned long)power->timer_wake_count,
             (unsigned long)power->other_wake_count);
  }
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
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_TIMER);
  free(power);
}
