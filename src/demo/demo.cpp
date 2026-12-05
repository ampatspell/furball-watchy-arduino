#include "demo.h"
#include "../base/util.h"
#include <Fonts/FreeMonoBold9pt7b.h> // after Watchy.h (from display.h), which brings in the GFX library it belongs to

#define DIRECTION_BASELINE 90 // px from the top: just above the middle
#define TAPS_BASELINE 120
#define DOUBLE_TAPS_BASELINE 140

struct Demo {
  DisplayRef display;               // not owned
  AccelerometerRef accelerometer;   // not owned, may be NULL
  AccelerometerDirection direction; // shown
  uint32_t tap_count;               // shown
  uint32_t double_tap_count;        // shown
  bool is_dirty;                    // has to be drawn
};

// Centred across the display.
static void prv_draw_text(DisplayRef display, const GFXfont *font, const char *text, int16_t baseline) {
  int16_t x, y;
  uint16_t w, h;
  display->setFont(font);
  display->getTextBounds(text, 0, 0, &x, &y, &w, &h);
  display->setCursor((display->width() - w) / 2 - x, baseline);
  display->print(text);
}

DemoRef demo_init(DemoOptions options) {
  GUARD_OPTIONS(options.display, "Demo needs a display");
  ALLOC_REF(DemoRef, demo);
  demo->display = options.display;
  demo->accelerometer = options.accelerometer;
  demo->is_dirty = true;
  return demo;
}

void demo_update(DemoRef demo) {
  if (!demo) {
    return;
  }
  AccelerometerDirection direction = accelerometer_get_direction(demo->accelerometer);
  uint32_t tap_count = accelerometer_get_tap_count(demo->accelerometer);
  uint32_t double_tap_count = accelerometer_get_double_tap_count(demo->accelerometer);
  if (direction == demo->direction && tap_count == demo->tap_count && double_tap_count == demo->double_tap_count) {
    return;
  }
  demo->direction = direction;
  demo->tap_count = tap_count;
  demo->double_tap_count = double_tap_count;
  demo->is_dirty = true;
}

void demo_draw(DemoRef demo) {
  if (!demo || !demo->is_dirty) {
    return;
  }
  demo->is_dirty = false;
  DisplayRef display = demo->display;

  const char *direction_text = demo->accelerometer ? accelerometer_get_direction_name(demo->direction) : "no sensor";

  display->setFullWindow();
  display->fillScreen(GxEPD_WHITE);
  display->setTextColor(GxEPD_BLACK);
  display->setTextWrap(false);
  prv_draw_text(display, &FreeMonoBold9pt7b, direction_text, DIRECTION_BASELINE);
  if (demo->accelerometer) {
    char text[32];
    snprintf(text, sizeof(text), "taps: %lu", (unsigned long)demo->tap_count);
    prv_draw_text(display, &FreeMonoBold9pt7b, text, TAPS_BASELINE);
    snprintf(text, sizeof(text), "double taps: %lu", (unsigned long)demo->double_tap_count);
    prv_draw_text(display, &FreeMonoBold9pt7b, text, DOUBLE_TAPS_BASELINE);
  }

  uint32_t start = millis();
  display->display(true); // partial: the base cleared the panel with a full refresh on boot
  display->powerOff();    // before hibernate, or the library takes the panel to be on at the next partial refresh
  display->hibernate();
  // A few ms means the panel isn't getting the commands
  LOG_INFO("Demo drew %s, %lu taps, %lu double taps in %lu ms", direction_text, (unsigned long)demo->tap_count,
           (unsigned long)demo->double_tap_count, (unsigned long)(millis() - start));
}

void demo_deinit(DemoRef demo) {
  if (!demo) {
    return;
  }
  free(demo);
}
