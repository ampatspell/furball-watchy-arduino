#include "charging_label.h"
#include "../base/util.h"
#include "../font/font.h"

#define CHARGING_LABEL_TEXT "Bzz…"
#define CHARGING_LABEL_WIDTH                                                                                                               \
  56 // px: the box it refreshes, in the middle; a multiple of 8, and so is its x, which the panel's windows round to
#define CHARGING_LABEL_HEIGHT 24 // px: "
#define CHARGING_LABEL_X ((WatchyDisplay::WIDTH - CHARGING_LABEL_WIDTH) / 2)
#define CHARGING_LABEL_Y ((WatchyDisplay::HEIGHT - CHARGING_LABEL_HEIGHT) / 2)
#define CHARGING_LABEL_TEXT_Y 1 // px from the box's top to the font's cell

struct ChargingLabel {
  DisplayRef display; // not owned
  bool is_visible;
  bool is_dirty; // changed and not drawn yet
};

static void prv_draw_text(DisplayRef display) {
  int16_t x = CHARGING_LABEL_X + (CHARGING_LABEL_WIDTH - font_get_text_width(CHARGING_LABEL_TEXT)) / 2;
  font_draw_text(display, CHARGING_LABEL_TEXT, x, CHARGING_LABEL_Y + CHARGING_LABEL_TEXT_Y, GxEPD_BLACK);
}

ChargingLabelRef charging_label_init(ChargingLabelOptions options) {
  GUARD_OPTIONS(options.display, "Charging label needs a display");
  ALLOC_REF(ChargingLabelRef, label);
  label->display = options.display;
  return label;
}

void charging_label_set_visible(ChargingLabelRef label, bool is_visible) {
  if (!label || is_visible == label->is_visible) {
    return;
  }
  label->is_visible = is_visible;
  label->is_dirty = true;
}

void charging_label_overlay(DisplayRef display, void *context) {
  ChargingLabelRef label = (ChargingLabelRef)context;
  if (!label) {
    return;
  }
  if (label->is_visible) {
    prv_draw_text(display);
  }
  label->is_dirty = false;
}

void charging_label_draw(ChargingLabelRef label) {
  if (!label || !label->is_dirty) {
    return;
  }
  label->is_dirty = false;
  DisplayRef display = label->display;
  display->setFullWindow(); // the buffer keeps the whole screen from the last draw; only the box is refreshed
  display->fillRect(CHARGING_LABEL_X, CHARGING_LABEL_Y, CHARGING_LABEL_WIDTH, CHARGING_LABEL_HEIGHT, GxEPD_WHITE);
  if (label->is_visible) {
    prv_draw_text(display);
  }
  uint32_t start = millis();
  display->displayWindow(CHARGING_LABEL_X, CHARGING_LABEL_Y, CHARGING_LABEL_WIDTH, CHARGING_LABEL_HEIGHT); // partial
  display->powerOff(); // before hibernate, or the library takes the panel to be on at the next partial refresh
  display->hibernate();
  LOG_INFO("Charging label %s in %lu ms", label->is_visible ? "shown" : "taken away", (unsigned long)(millis() - start));
}

void charging_label_deinit(ChargingLabelRef label) {
  if (!label) {
    return;
  }
  free(label);
}
