#include "demo.h"
#include "../app/base/util.h"
#include <Fonts/FreeMonoBold18pt7b.h> // after Watchy.h (from display.h), which brings in the GFX library it belongs to
#include <Fonts/FreeMonoBold9pt7b.h>

#define TITLE_TEXT "Watchy"
#define TITLE_BASELINE 107   // px from the top; centres the title
#define BUTTONS_BASELINE 150 // px from the top
#define RELEASED_MS 1000     // how long names stay on screen after release; a tap is over before its name is drawn
#define BUTTONS_TEXT_SIZE 32 // fits every name with spaces between; on screen too, in the 9 pt font

struct Demo {
  DisplayRef display;                     // not owned
  ButtonsRef buttons;                     // not owned
  uint32_t press_counts[BUTTON_ID_COUNT]; // at the last update
  uint32_t pressed;                       // the buttons shown, a bit for each ButtonId
  uint32_t shown_ms;                      // when they were last pressed or drawn
  bool is_dirty;                          // has to be drawn
  bool has_drawn;                         // the first draw is a full refresh, the rest are partial
};

// The buttons held down or pressed since the last call, a bit for each ButtonId.
static uint32_t prv_take_pressed(DemoRef demo) {
  uint32_t pressed = 0;
  for (int i = 0; i < BUTTON_ID_COUNT; i++) {
    uint32_t count = buttons_get_press_count(demo->buttons, (ButtonId)i);
    if (count != demo->press_counts[i] || buttons_is_pressed(demo->buttons, (ButtonId)i)) {
      pressed |= 1u << i;
    }
    demo->press_counts[i] = count;
  }
  return pressed;
}

// Writes the names of the pressed buttons with spaces between, e.g. "menu up"; empty if none.
static void prv_get_buttons_text(DemoRef demo, char *text, size_t size) {
  text[0] = '\0';
  for (int i = 0; i < BUTTON_ID_COUNT; i++) {
    if (demo->pressed & (1u << i)) {
      if (text[0]) {
        strlcat(text, " ", size);
      }
      strlcat(text, buttons_get_name(demo->buttons, (ButtonId)i), size);
    }
  }
}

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
  GUARD_OPTIONS(options.display && options.buttons, "Demo needs a display and buttons");
  ALLOC_REF(DemoRef, demo);
  demo->display = options.display;
  demo->buttons = options.buttons;
  demo->is_dirty = true;
  return demo;
}

void demo_update(DemoRef demo) {
  if (!demo) {
    return;
  }
  uint32_t pressed = prv_take_pressed(demo);
  if (pressed) {
    demo->shown_ms = millis();
  } else if (millis() - demo->shown_ms < RELEASED_MS) {
    return;
  }
  if (pressed == demo->pressed) {
    return;
  }
  demo->pressed = pressed;
  demo->is_dirty = true;
}

void demo_draw(DemoRef demo) {
  if (!demo || !demo->is_dirty) {
    return;
  }
  demo->is_dirty = false;
  DisplayRef display = demo->display;

  char buttons_text[BUTTONS_TEXT_SIZE];
  prv_get_buttons_text(demo, buttons_text, sizeof(buttons_text));

  display->setFullWindow();
  display->fillScreen(GxEPD_WHITE);
  display->setTextColor(GxEPD_BLACK);
  display->setTextWrap(false);
  prv_draw_text(display, &FreeMonoBold18pt7b, TITLE_TEXT, TITLE_BASELINE);
  prv_draw_text(display, &FreeMonoBold9pt7b, buttons_text, BUTTONS_BASELINE);

  bool is_partial = demo->has_drawn;
  uint32_t start = millis();
  display->display(is_partial);
  display->powerOff(); // before hibernate, or the library takes the panel to be on at the next partial refresh
  display->hibernate();
  demo->has_drawn = true;
  demo->shown_ms = millis();
  // A few ms means the panel isn't getting the commands
  LOG_INFO("Demo drew buttons \"%s\" in %lu ms (%s)", buttons_text, (unsigned long)(millis() - start),
           is_partial ? "partial" : "full");
}

void demo_deinit(DemoRef demo) {
  if (!demo) {
    return;
  }
  free(demo);
}
