#include "demo.h"
#include "../app/base/util.h"
#include <Fonts/FreeMonoBold18pt7b.h> // after Watchy.h (from display.h), which brings in the GFX library it belongs to

#define DEMO_TEXT "Watchy"

struct Demo {
  DisplayRef display; // not owned
  bool is_dirty;      // has to be drawn
};

DemoRef demo_init(DemoOptions options) {
  GUARD_OPTIONS(options.display, "Demo needs a display");
  ALLOC_REF(DemoRef, demo);
  demo->display = options.display;
  demo->is_dirty = true;
  return demo;
}

void demo_draw(DemoRef demo) {
  if (!demo || !demo->is_dirty) {
    return;
  }
  demo->is_dirty = false;
  DisplayRef display = demo->display;

  display->setFullWindow();
  display->fillScreen(GxEPD_WHITE);
  display->setFont(&FreeMonoBold18pt7b);
  display->setTextColor(GxEPD_BLACK);
  display->setTextWrap(false);

  // The cursor is on the text's baseline, so centre by its bounds
  int16_t x, y;
  uint16_t w, h;
  display->getTextBounds(DEMO_TEXT, 0, 0, &x, &y, &w, &h);
  display->setCursor((display->width() - w) / 2 - x, (display->height() - h) / 2 - y);
  display->print(DEMO_TEXT);

  LOG_INFO("Demo drawing \"%s\" (%u x %u)", DEMO_TEXT, w, h);
  uint32_t start = millis();
  display->display(false); // full refresh
  // A real refresh takes about 2 s; a few ms means the panel isn't getting the commands
  LOG_INFO("Demo drew in %lu ms", (unsigned long)(millis() - start));
  display->hibernate();
}

void demo_deinit(DemoRef demo) {
  if (!demo) {
    return;
  }
  free(demo);
}
