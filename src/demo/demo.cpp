#include "demo.h"
#include "../base/util.h"
#include <Watchy.h>

#include <Fonts/FreeMonoBold18pt7b.h> // after Watchy.h, which brings in the GFX library it belongs to

#define DEMO_TEXT "Watchy"

struct Demo {
  GxEPD2_BW<WatchyDisplay, WatchyDisplay::HEIGHT> *display; // the library's, not owned
};

DemoRef demo_init(void) {
  ALLOC_REF(DemoRef, demo);
  demo->display = &Watchy::display;
  // By default the library light-sleeps while the panel is busy. That cuts off USB, and after a USB upload the sketch
  // never came back from the first refresh; without the callback it just waits.
  demo->display->epd2.setBusyCallback(NULL);
  demo->display->epd2.initWatchy();
  LOG_INFO("Demo display ready: %d x %d, busy pin: %d", demo->display->width(), demo->display->height(),
           digitalRead(DISPLAY_BUSY));
  return demo;
}

void demo_draw(DemoRef demo) {
  if (!demo) {
    return;
  }
  auto *display = demo->display;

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
