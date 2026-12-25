#include "power_label.h"
#include "../base/util.h"
#include "../font/font.h"

#define POWER_LABEL_WIDTH 40  // px: the black box, at the top right; a multiple of 8, which the panel's windows round to
#define POWER_LABEL_HEIGHT 24 // px: "
#define POWER_LABEL_X (WatchyDisplay::WIDTH - POWER_LABEL_WIDTH)
#define POWER_LABEL_TEXT_Y 2 // px from the box's top to the font's cell: centres the capitals, which start a few px into the cell

struct PowerLabel {
  DisplayRef display; // not owned
  PowerRef power;     // not owned
  PowerState state;   // shown, as of the last update
  bool is_dirty;      // changed and not drawn yet
};

static const char *prv_get_text(PowerState state) {
  return state == POWER_STATE_SLEEPING ? "OFF" : "ON";
}

static void prv_draw_label(PowerLabelRef label, DisplayRef display) {
  const char *text = prv_get_text(label->state);
  display->fillRect(POWER_LABEL_X, 0, POWER_LABEL_WIDTH, POWER_LABEL_HEIGHT, GxEPD_BLACK);
  int16_t x = POWER_LABEL_X + (POWER_LABEL_WIDTH - font_get_text_width(text)) / 2;
  font_draw_text(display, text, x, POWER_LABEL_TEXT_Y, GxEPD_WHITE);
}

PowerLabelRef power_label_init(PowerLabelOptions options) {
  GUARD_OPTIONS(options.display && options.power, "Power label needs a display and the power");
  ALLOC_REF(PowerLabelRef, label);
  label->display = options.display;
  label->power = options.power;
  label->state = power_get_state(options.power);
  label->is_dirty = true;
  return label;
}

void power_label_update(PowerLabelRef label) {
  if (!label) {
    return;
  }
  PowerState state = power_get_state(label->power);
  if (state == label->state) {
    return;
  }
  label->state = state;
  label->is_dirty = true;
}

void power_label_overlay(DisplayRef display, void *context) {
  PowerLabelRef label = (PowerLabelRef)context;
  if (!label) {
    return;
  }
  prv_draw_label(label, display);
  label->is_dirty = false;
}

void power_label_draw(PowerLabelRef label) {
  if (!label || !label->is_dirty) {
    return;
  }
  label->is_dirty = false;
  DisplayRef display = label->display;
  display->setFullWindow(); // the buffer keeps the whole screen from the last draw; only the corner is refreshed
  prv_draw_label(label, display);
  uint32_t start = millis();
  display->displayWindow(POWER_LABEL_X, 0, POWER_LABEL_WIDTH, POWER_LABEL_HEIGHT); // partial
  display->powerOff(); // before hibernate, or the library takes the panel to be on at the next partial refresh
  display->hibernate();
  LOG_INFO("Power label drew %s in %lu ms", prv_get_text(label->state), (unsigned long)(millis() - start));
}

void power_label_deinit(PowerLabelRef label) {
  if (!label) {
    return;
  }
  free(label);
}
