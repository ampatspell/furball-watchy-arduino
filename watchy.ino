#include "src/app/base/base.h"

static BaseRef s_base;

void setup() {
  s_base = base_init();
}

void loop() {
  base_loop(s_base);
}
