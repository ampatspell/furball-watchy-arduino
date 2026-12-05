#include "cat.h"
#include "../base/util.h"
#include "../generated/bill_the_cat_ack_zoom.h"

#define FRAME_COUNT BILL_THE_CAT_ACK_ZOOM_FRAMES // the last one is all black: inside the mouth

struct Cat {
  DisplayRef display; // not owned
  CatHandler did_end;
  DisplayOverlay overlay;
  void *context;
  bool is_playing;
  uint8_t frame;       // the one to draw, or drawn; < FRAME_COUNT
  bool is_drawn;       // frame has been drawn
  int16_t drawn_frame; // the last one drawn, or -1
  bool needs_redraw;   // drawn_frame has to be drawn again
  bool is_panel_on;    // left on between frames; put to sleep after the last one, or at the next cat_draw after cat_stop
};

// Powers the panel off and puts it to sleep; the picture stays. Waking it for the next frame costs about 100 ms, and powering it off
// about 150 ms, so it stays on while frames follow.
static void prv_sleep_panel(CatRef cat) {
  if (!cat->is_panel_on) {
    return;
  }
  cat->display->powerOff(); // before hibernate, or the library takes the panel to be on at the next partial refresh
  cat->display->hibernate();
  cat->is_panel_on = false;
}

static void prv_draw_frame(DisplayRef display, uint8_t frame) {
  display->setFullWindow();
  display->fillScreen(GxEPD_WHITE); // behind the bitmap, which sets only its black pixels
  display->drawBitmap((display->width() - BILL_THE_CAT_ACK_ZOOM_WIDTH) / 2, (display->height() - BILL_THE_CAT_ACK_ZOOM_HEIGHT) / 2,
                      bill_the_cat_ack_zoom[frame], BILL_THE_CAT_ACK_ZOOM_WIDTH, BILL_THE_CAT_ACK_ZOOM_HEIGHT, GxEPD_BLACK);
}

CatRef cat_init(CatOptions options) {
  GUARD_OPTIONS(options.display, "Cat needs a display");
  ALLOC_REF(CatRef, cat);
  cat->display = options.display;
  cat->did_end = options.did_end;
  cat->overlay = options.overlay;
  cat->context = options.context;
  cat->drawn_frame = -1;
  return cat;
}

void cat_play(CatRef cat) {
  if (!cat) {
    return;
  }
  cat->is_playing = true;
  cat->frame = 0;
  cat->is_drawn = false;
}

void cat_stop(CatRef cat) {
  if (!cat) {
    return;
  }
  cat->is_playing = false;
}

void cat_redraw(CatRef cat) {
  if (!cat || cat->drawn_frame < 0) {
    return;
  }
  cat->needs_redraw = true;
}

bool cat_is_playing(CatRef cat) {
  return cat && cat->is_playing;
}

uint8_t cat_get_frames_left(CatRef cat) {
  if (!cat || !cat->is_playing) {
    return 0;
  }
  return FRAME_COUNT - cat->frame - (cat->is_drawn ? 1 : 0);
}

void cat_update(CatRef cat) {
  if (!cat || !cat->is_playing || !cat->is_drawn) {
    return;
  }
  if (cat->frame + 1 < FRAME_COUNT) {
    cat->frame++;
    cat->is_drawn = false;
    return;
  }
  cat->is_playing = false;
  if (cat->did_end) {
    cat->did_end(cat->context);
  }
}

void cat_draw(CatRef cat) {
  if (!cat) {
    return;
  }
  uint8_t frame;
  if (cat->is_playing && !cat->is_drawn) {
    frame = cat->frame;
  } else if (cat->needs_redraw) {
    frame = cat->drawn_frame;
  } else {
    prv_sleep_panel(cat); // after cat_stop
    return;
  }
  DisplayRef display = cat->display;
  prv_draw_frame(display, frame);
  if (cat->overlay) {
    cat->overlay(display, cat->context);
  }
  uint32_t start = millis();
  bool is_more = cat->is_playing && frame + 1 < FRAME_COUNT;
  if (is_more) {
    display_refresh_fast(display); // more ghosting, cleaned up by the last frame's
  } else {
    display->display(true); // partial: the base cleared the panel with a full refresh on boot
  }
  cat->is_panel_on = true;
  uint32_t refreshed = millis();
  if (!is_more) {
    prv_sleep_panel(cat);
  }
  if (cat->is_playing && frame == cat->frame) {
    cat->is_drawn = true;
  }
  cat->drawn_frame = frame;
  cat->needs_redraw = false;
  LOG_INFO("Cat drew frame %u of %u in %lu ms (%lu ms to put the panel to sleep)", frame + 1, FRAME_COUNT,
           (unsigned long)(refreshed - start), (unsigned long)(millis() - refreshed));
}

void cat_deinit(CatRef cat) {
  if (!cat) {
    return;
  }
  prv_sleep_panel(cat);
  free(cat);
}
