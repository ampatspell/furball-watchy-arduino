#include "message.h"
#include "../base/util.h"
#include "../font/font.h"

#define MESSAGE_MARGIN 8    // px on the left and right that the text keeps clear of
#define MESSAGE_MAX_LINES 8 // more are cut off

struct Message {
  DisplayRef display; // not owned
  DisplayOverlay overlay;
  void *context;
  const char *text; // the last shown, not owned; NULL: none yet
  bool is_dirty;    // has to be drawn
};

MessageRef message_init(MessageOptions options) {
  GUARD_OPTIONS(options.display, "Message needs a display");
  ALLOC_REF(MessageRef, message);
  message->display = options.display;
  message->overlay = options.overlay;
  message->context = options.context;
  return message;
}

void message_show(MessageRef message, const char *text) {
  if (!message) {
    return;
  }
  if (!text) {
    message_hide(message);
    return;
  }
  message->text = text;
  message->is_dirty = true;
}

void message_hide(MessageRef message) {
  if (!message) {
    return;
  }
  message->is_dirty = false;
}

void message_redraw(MessageRef message) {
  if (!message || !message->text) {
    return;
  }
  message->is_dirty = true;
}

void message_draw(MessageRef message) {
  if (!message || !message->is_dirty) {
    return;
  }
  message->is_dirty = false;
  DisplayRef display = message->display;

  display->setFullWindow();
  display->fillScreen(GxEPD_BLACK);

  int16_t width = display->width() - 2 * MESSAGE_MARGIN;
  FontLine lines[MESSAGE_MAX_LINES];
  uint8_t count = font_wrap_text(message->text, width, lines, MESSAGE_MAX_LINES);
  int16_t top = (display->height() - count * FONT_HEIGHT) / 2;
  font_draw_lines(display, lines, count, MESSAGE_MARGIN, top, width, FONT_ALIGN_LEFT, GxEPD_WHITE);
  if (message->overlay) {
    message->overlay(display, message->context);
  }

  uint32_t start = millis();
  display->display(true); // partial: the base cleared the panel with a full refresh on boot
  display->powerOff();    // before hibernate, or the library takes the panel to be on at the next partial refresh
  display->hibernate();
  LOG_INFO("Message drew \"%s\" in %u lines in %lu ms", message->text, count, (unsigned long)(millis() - start));
}

void message_deinit(MessageRef message) {
  if (!message) {
    return;
  }
  free(message);
}
