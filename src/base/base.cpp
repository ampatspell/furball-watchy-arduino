#include "base.h"
#include "../app.h"
#include "util.h"

#define SERIAL_BAUD 115200
#define SERIAL_WAIT_MS 2000 // how long to wait on boot for the USB serial monitor, so it gets the first logs

struct Base {
  DisplayRef display; // the library's, not owned
  ButtonsRef buttons;
  AccelerometerRef accelerometer; // NULL if the sensor didn't answer: the watch works without it
  AppRef app;
};

static void prv_serial_begin(void) {
  Serial.begin(SERIAL_BAUD);
  uint32_t start = millis();
  while (!Serial && millis() - start < SERIAL_WAIT_MS) {
    delay(10);
  }
}

// Called over and over while the panel is busy, which blocks the loop: keeps reading the buttons, so presses made
// during a refresh aren't missed.
static void prv_display_is_busy(const void *context) {
  BaseRef base = (BaseRef)context;
  buttons_update(base->buttons);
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
}

static void prv_did_release(ButtonId id, void *context) {
  BaseRef base = (BaseRef)context;
  LOG_INFO("Button %s released", buttons_get_name(base->buttons, id));
}

static void prv_did_change_steps(uint32_t steps, void *context) {
  LOG_INFO("Accelerometer steps: %lu", (unsigned long)steps);
}

static void prv_did_change_direction(AccelerometerDirection direction, void *context) {
  LOG_INFO("Accelerometer direction: %s", accelerometer_get_direction_name(direction));
}

static void prv_did_tilt(void *context) {
  LOG_INFO("Accelerometer wrist tilt");
}

static void prv_did_tap(void *context) {
  LOG_INFO("Accelerometer tap");
}

static void prv_did_double_tap(void *context) {
  LOG_INFO("Accelerometer double tap");
}

BaseRef base_init(void) {
  prv_serial_begin();
  LOG_INFO("Base starting, reset reason: %d", (int)esp_reset_reason());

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

  Wire.begin(WATCHY_V3_SDA, WATCHY_V3_SCL); // the accelerometer's I2C bus
  base->accelerometer = accelerometer_init(AccelerometerOptions{
      .handlers =
          AccelerometerHandlers{
              .did_change_steps = prv_did_change_steps,
              .did_change_direction = prv_did_change_direction,
              .did_tilt = prv_did_tilt,
              .did_tap = prv_did_tap,
              .did_double_tap = prv_did_double_tap,
          },
      .context = base,
  }); // on failure it has logged why, and the base goes on without it

  base->app = app_init(AppOptions{.base = base}); // last: it uses the rest
  GUARD_INIT(base->app, base_deinit, base);

  LOG_INFO("Base started");
  return base;
}

void base_loop(BaseRef base) {
  if (!base) {
    return;
  }
  buttons_update(base->buttons);
  accelerometer_update(base->accelerometer);
  app_update(base->app);
  app_draw(base->app);
  delay(5); // the board never sleeps: let the CPU idle between updates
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

void base_deinit(BaseRef base) {
  if (!base) {
    return;
  }
  app_deinit(base->app);
  accelerometer_deinit(base->accelerometer);
  buttons_deinit(base->buttons);
  free(base);
}
