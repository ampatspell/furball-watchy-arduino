#include "app.h"
#include "base/util.h"
#include "demo/demo.h"

struct App {
  BaseRef base; // not owned
  DemoRef demo;
};

AppRef app_init(AppOptions options) {
  GUARD_OPTIONS(options.base, "App needs a base");
  ALLOC_REF(AppRef, app);
  app->base = options.base;

  app->demo = demo_init(DemoOptions{
      .display = base_get_display(app->base),
      .accelerometer = base_get_accelerometer(app->base),
      .power = base_get_power(app->base),
  });
  GUARD_INIT(app->demo, app_deinit, app);

  return app;
}

void app_update(AppRef app) {
  if (!app) {
    return;
  }
  demo_update(app->demo);
}

void app_draw(AppRef app) {
  if (!app) {
    return;
  }
  demo_draw(app->demo);
}

void app_deinit(AppRef app) {
  if (!app) {
    return;
  }
  demo_deinit(app->demo);
  free(app);
}
