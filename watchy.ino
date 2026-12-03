#include "src/base/app.h"

static AppRef s_app;

void setup() {
  s_app = app_init();
}

void loop() {
  app_loop(s_app);
}
