#include "base.h"
#include "../app.h"
#include "util.h"

#define SERIAL_BAUD 115200
#define SERIAL_WAIT_MS 2000  // how long to wait on boot for the USB serial monitor, so it gets the first logs
#define I2C_HZ 400000        // fast mode, which the accelerometer (the only device on the bus) takes: reads take a quarter of the time
#define I2C_RECOVER_CLOCKS 9 // a device stuck mid-byte lets go of SDA within 8 clocks and its acknowledge
#define IDLE_MS 2000         // without buttons, taps, tilts or turns, before the board sleeps; the app keeps it awake while it animates
#define STATUS_MS 60000      // how often it logs its status, awake or sleeping; sleeping, on the first wake after
#define LOG_DUMP_KEY 'l'     // typed in the serial monitor: prints the log that a reset keeps (log.h)

struct Base {
  DisplayRef display; // the library's, not owned
  ButtonsRef buttons;
  AccelerometerRef accelerometer; // NULL if the sensor didn't answer: the watch works without it
  VibrationRef vibration;
  PowerRef power;
  AppRef app;
  uint32_t status_ms; // last status log
};

static void prv_serial_begin(void) {
  Serial.begin(SERIAL_BAUD);
  uint32_t start = millis();
  while (!Serial && millis() - start < SERIAL_WAIT_MS) {
    delay(10);
  }
}

// A reset (an upload, the reset button) can land in the middle of an I2C read: the accelerometer doesn't reset with
// the board and holds SDA low, waiting for the rest of its byte, and Wire.begin doesn't free it. Clocks SCL by hand
// until it lets go, then sends a stop.
static void prv_i2c_recover(void) {
  pinMode(WATCHY_V3_SDA, INPUT_PULLUP);
  pinMode(WATCHY_V3_SCL, OUTPUT_OPEN_DRAIN);
  digitalWrite(WATCHY_V3_SCL, HIGH);
  delayMicroseconds(5);
  if (digitalRead(WATCHY_V3_SDA) == HIGH) {
    return;
  }
  for (int i = 0; i < I2C_RECOVER_CLOCKS && digitalRead(WATCHY_V3_SDA) == LOW; i++) {
    digitalWrite(WATCHY_V3_SCL, LOW);
    delayMicroseconds(5);
    digitalWrite(WATCHY_V3_SCL, HIGH);
    delayMicroseconds(5);
  }
  pinMode(WATCHY_V3_SDA, OUTPUT_OPEN_DRAIN); // stop: SDA low to high while SCL is high
  digitalWrite(WATCHY_V3_SDA, LOW);
  delayMicroseconds(5);
  digitalWrite(WATCHY_V3_SDA, HIGH);
  delayMicroseconds(5);
  LOG_INFO("I2C bus was stuck, freed it");
}

// Called over and over while the panel is busy, which blocks the loop: keeps reading the buttons, so presses made
// during a refresh aren't missed, and turns the motor off on time.
static void prv_display_is_busy(const void *context) {
  BaseRef base = (BaseRef)context;
  buttons_update(base->buttons);
  vibration_update(base->vibration);
  delay(1);
}

static DisplayRef prv_display_begin(BaseRef base) {
  DisplayRef display = &Watchy::display;
  // By default the library light-sleeps while the panel is busy. That cuts off USB, and after a USB upload the sketch
  // never came back from the first refresh; ours only waits.
  display->epd2.setBusyCallback(prv_display_is_busy, base);
  display->epd2.initWatchy();
  LOG_INFO("Display ready: %d x %d, busy pin: %d", display->width(), display->height(), digitalRead(DISPLAY_BUSY));

  // Clears what the last run left with a full refresh, which the first draw after boot has to be; draws after it can
  // be partial.
  uint32_t start = millis();
  display->setFullWindow();
  display->fillScreen(GxEPD_WHITE);
  display->display(false);
  display->powerOff(); // before hibernate, or the library takes the panel to be on at the next partial refresh
  display->hibernate();
  // A few ms means the panel isn't getting the commands
  LOG_INFO("Display cleared in %lu ms", (unsigned long)(millis() - start));
  return display;
}

static void prv_did_press(ButtonId id, void *context) {
  BaseRef base = (BaseRef)context;
  LOG_INFO("Button %s pressed", buttons_get_name(base->buttons, id));
  power_wake(base->power);
}

static void prv_did_release(ButtonId id, void *context) {
  BaseRef base = (BaseRef)context;
  LOG_INFO("Button %s released", buttons_get_name(base->buttons, id));
  power_wake(base->power);
}

static void prv_did_change_direction(AccelerometerDirection direction, void *context) {
  BaseRef base = (BaseRef)context;
  LOG_INFO("Accelerometer direction: %s", accelerometer_get_direction_name(direction));
  power_wake(base->power);
}

static void prv_did_change_power(PowerState state, void *context) {
  BaseRef base = (BaseRef)context;
  LOG_INFO("Power: %s%s", power_get_state_name(state),
           state == POWER_STATE_SLEEPING && power_is_usb_connected(base->power) ? " (but not while on USB)" : "");
}

// One line with what tells a sleeping board's troubles apart: whether it still wakes, from what, and the battery.
static void prv_log_status(BaseRef base) {
  char wakes[160];
  power_format_wakes(base->power, wakes, sizeof(wakes));
  char usb[48] = "";
  if (power_is_usb_connected(base->power)) {
    snprintf(usb, sizeof(usb), " (USB, charger pin %lu mV)", (unsigned long)power_get_charger_mv(base->power));
  }
  AccelerometerRef accelerometer = base->accelerometer;
  LOG_INFO("Status: up %lu s, %s, battery %lu mV%s, %s; accelerometer %s, pin %s, bus errors %lu", (unsigned long)(millis() / 1000),
           power_get_state_name(power_get_state(base->power)), (unsigned long)power_get_battery_mv(base->power), usb, wakes,
           accelerometer ? accelerometer_get_direction_name(accelerometer_get_direction(accelerometer)) : "missing",
           digitalRead(ACC_INT_1_PIN) == HIGH ? "high" : "low", (unsigned long)accelerometer_get_bus_error_count(accelerometer));
}

static void prv_update_status(BaseRef base) {
  uint32_t now = millis();
  if (now - base->status_ms >= STATUS_MS) {
    base->status_ms = now;
    prv_log_status(base);
  }
}

static void prv_read_serial(BaseRef base) {
  while (Serial.available() > 0) {
    if (Serial.read() == LOG_DUMP_KEY) {
      prv_log_status(base);
      log_dump();
    }
  }
}

BaseRef base_init(void) {
  log_begin((int)esp_reset_reason());
  prv_serial_begin();
  LOG_INFO("Base starting, reset reason: %d; type %c in the monitor for the log", (int)esp_reset_reason(), LOG_DUMP_KEY);

  ALLOC_REF(BaseRef, base);

  base->display = prv_display_begin(base);

  base->buttons = buttons_init(ButtonsOptions{
      .handlers =
          ButtonsHandlers{
              .did_press = prv_did_press,
              .did_release = prv_did_release,
          },
      .context = base,
  });
  GUARD_INIT(base->buttons, base_deinit, base);

  prv_i2c_recover();
  Wire.begin(WATCHY_V3_SDA, WATCHY_V3_SCL, I2C_HZ); // the accelerometer's I2C bus
  base->accelerometer = accelerometer_init(AccelerometerOptions{
      .handlers =
          AccelerometerHandlers{
              .did_change_direction = prv_did_change_direction,
          },
      .context = base,
  }); // on failure it has logged why, and the base goes on without it

  base->vibration = vibration_init();
  GUARD_INIT(base->vibration, base_deinit, base);

  base->power = power_init(PowerOptions{
      .idle_ms = IDLE_MS,
      .did_change = prv_did_change_power,
      .context = base,
  }); // after the buttons and the accelerometer, which set up the pins it wakes on
  GUARD_INIT(base->power, base_deinit, base);

  base->app = app_init(AppOptions{.base = base}); // last: it uses the rest
  GUARD_INIT(base->app, base_deinit, base);

  prv_log_status(base);
  base->status_ms = millis();
  LOG_INFO("Base started");
  return base;
}

void base_loop(BaseRef base) {
  if (!base) {
    return;
  }
  prv_read_serial(base);
  buttons_update(base->buttons);
  accelerometer_update(base->accelerometer);
  vibration_update(base->vibration);
  prv_update_status(base);
  power_update(base->power); // before the app, so it can show the change before the board sleeps
  // Before the board can sleep at the end of this loop; from here, not the power's handler, which a press can run during a refresh
  accelerometer_set_low_power(base->accelerometer, power_get_state(base->power) == POWER_STATE_SLEEPING);
  app_update(base->app);
  app_draw(base->app);
  if (accelerometer_is_busy(base->accelerometer)) {
    delay(5); // a single tap is due soon, or a turn: don't wait for the next wake
  } else if (vibration_is_playing(base->vibration)) {
    delay(5); // nothing would wake the board to turn the motor off on time
  } else {
    power_sleep(base->power); // or waits a few ms when awake
  }
}

DisplayRef base_get_display(BaseRef base) {
  return base ? base->display : NULL;
}

ButtonsRef base_get_buttons(BaseRef base) {
  return base ? base->buttons : NULL;
}

AccelerometerRef base_get_accelerometer(BaseRef base) {
  return base ? base->accelerometer : NULL;
}

VibrationRef base_get_vibration(BaseRef base) {
  return base ? base->vibration : NULL;
}

PowerRef base_get_power(BaseRef base) {
  return base ? base->power : NULL;
}

void base_deinit(BaseRef base) {
  if (!base) {
    return;
  }
  app_deinit(base->app);
  power_deinit(base->power);
  vibration_deinit(base->vibration);
  accelerometer_deinit(base->accelerometer);
  buttons_deinit(base->buttons);
  free(base);
}
