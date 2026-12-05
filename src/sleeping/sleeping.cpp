#include "sleeping.h"
#include "../base/util.h"

#define SLEEPING_X 11     // px: the circle's centre
#define SLEEPING_Y 11     // "
#define SLEEPING_RADIUS 5 // px: the black circle
#define SLEEPING_BORDER 2 // px: the white ring around it
#define SLEEPING_CORNER                                                                                                                    \
  32 // px: the square at the top left that sleeping_draw refreshes; a multiple of 8, which the panel's windows round to

struct Sleeping {
  DisplayRef display; // not owned
  bool is_visible;
  bool is_dirty; // changed and not drawn yet
};

static void prv_draw_circle(DisplayRef display) {
  display->fillCircle(SLEEPING_X, SLEEPING_Y, SLEEPING_RADIUS + SLEEPING_BORDER, GxEPD_WHITE);
  display->fillCircle(SLEEPING_X, SLEEPING_Y, SLEEPING_RADIUS, GxEPD_BLACK);
}

SleepingRef sleeping_init(SleepingOptions options) {
  GUARD_OPTIONS(options.display, "Sleeping needs a display");
  ALLOC_REF(SleepingRef, sleeping);
  sleeping->display = options.display;
  return sleeping;
}

void sleeping_set_visible(SleepingRef sleeping, bool is_visible) {
  if (!sleeping || is_visible == sleeping->is_visible) {
    return;
  }
  sleeping->is_visible = is_visible;
  sleeping->is_dirty = true;
}

bool sleeping_is_visible(SleepingRef sleeping) {
  return sleeping && sleeping->is_visible;
}

void sleeping_overlay(DisplayRef display, void *context) {
  SleepingRef sleeping = (SleepingRef)context;
  if (!sleeping) {
    return;
  }
  if (sleeping->is_visible) {
    prv_draw_circle(display);
  }
  sleeping->is_dirty = false;
}

void sleeping_draw(SleepingRef sleeping) {
  if (!sleeping || !sleeping->is_dirty) {
    return;
  }
  sleeping->is_dirty = false;
  DisplayRef display = sleeping->display;
  display->setFullWindow(); // the buffer keeps the whole screen from the last draw; only the corner is refreshed
  if (sleeping->is_visible) {
    prv_draw_circle(display); // over what the buffer still holds from the last draw
  } else {
    display->fillRect(0, 0, SLEEPING_CORNER, SLEEPING_CORNER, GxEPD_WHITE);
  }
  uint32_t start = millis();
  display->displayWindow(0, 0, SLEEPING_CORNER, SLEEPING_CORNER); // partial
  display->powerOff(); // before hibernate, or the library takes the panel to be on at the next partial refresh
  display->hibernate();
  LOG_INFO("Sleeping drew %s in %lu ms", sleeping->is_visible ? "the circle" : "white", (unsigned long)(millis() - start));
}

void sleeping_deinit(SleepingRef sleeping) {
  if (!sleeping) {
    return;
  }
  free(sleeping);
}
