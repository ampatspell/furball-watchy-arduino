#include "app.h"
#include "../demo/demo.h"
#include "util.h"

#define SERIAL_BAUD 115200
#define SERIAL_WAIT_MS 2000 // how long to wait on boot for the USB serial monitor, so it gets the first logs

struct App {
  DemoRef demo;
};

static void prv_serial_begin(void) {
  Serial.begin(SERIAL_BAUD);
  uint32_t start = millis();
  while (!Serial && millis() - start < SERIAL_WAIT_MS) {
    delay(10);
  }
}

AppRef app_init(void) {
  prv_serial_begin();
  LOG_INFO("App starting, reset reason: %d", (int)esp_reset_reason());

  ALLOC_REF(AppRef, app);

  app->demo = demo_init();
  GUARD_INIT(app->demo, app_deinit, app);

  demo_draw(app->demo);

  LOG_INFO("App started");
  return app;
}

void app_loop(AppRef app) {
  if (!app) {
    return;
  }
}

void app_deinit(AppRef app) {
  if (!app) {
    return;
  }
  demo_deinit(app->demo);
  free(app);
}
