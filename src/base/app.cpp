#include "app.h"
#include "../demo/demo.h"
#include "util.h"

#define SERIAL_BAUD 115200
#define SERIAL_WAIT_MS 2000 // how long to wait on boot for the USB serial monitor, so it gets the first logs

struct App {
  DisplayRef display; // the library's, not owned
  ButtonsRef buttons;
  DemoRef demo;
};

static void prv_serial_begin(void) {
  Serial.begin(SERIAL_BAUD);
  uint32_t start = millis();
  while (!Serial && millis() - start < SERIAL_WAIT_MS) {
    delay(10);
  }
}

static DisplayRef prv_display_begin(void) {
  DisplayRef display = &Watchy::display;
  // By default the library light-sleeps while the panel is busy. That cuts off USB, and after a USB upload the sketch
  // never came back from the first refresh; without the callback it just waits.
  display->epd2.setBusyCallback(NULL);
  display->epd2.initWatchy();
  LOG_INFO("Display ready: %d x %d, busy pin: %d", display->width(), display->height(), digitalRead(DISPLAY_BUSY));
  return display;
}

static void prv_did_press(ButtonId id, void *context) {
  AppRef app = (AppRef)context;
  LOG_INFO("Button %s pressed", buttons_get_name(app->buttons, id));
}

static void prv_did_release(ButtonId id, void *context) {
  AppRef app = (AppRef)context;
  LOG_INFO("Button %s released", buttons_get_name(app->buttons, id));
}

AppRef app_init(void) {
  prv_serial_begin();
  LOG_INFO("App starting, reset reason: %d", (int)esp_reset_reason());

  ALLOC_REF(AppRef, app);

  app->display = prv_display_begin();

  app->buttons = buttons_init(ButtonsOptions{
      .handlers =
          ButtonsHandlers{
              .did_press = prv_did_press,
              .did_release = prv_did_release,
          },
      .context = app,
  });
  GUARD_INIT(app->buttons, app_deinit, app);

  app->demo = demo_init(DemoOptions{.display = app->display});
  GUARD_INIT(app->demo, app_deinit, app);

  demo_draw(app->demo);

  LOG_INFO("App started");
  return app;
}

void app_loop(AppRef app) {
  if (!app) {
    return;
  }
  buttons_update(app->buttons);
  delay(5); // the board never sleeps: let the CPU idle between updates
}

DisplayRef app_get_display(AppRef app) {
  return app ? app->display : NULL;
}

ButtonsRef app_get_buttons(AppRef app) {
  return app ? app->buttons : NULL;
}

void app_deinit(AppRef app) {
  if (!app) {
    return;
  }
  demo_deinit(app->demo);
  buttons_deinit(app->buttons);
  free(app);
}
