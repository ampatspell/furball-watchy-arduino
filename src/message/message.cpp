#include "message.h"
#include "../base/util.h"
#include "../font/font.h"

#define MESSAGE_MARGIN 8 // px on every side that the text keeps clear of: leaves room for 8 lines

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

  uint8_t count = font_draw(display, FontDrawOptions{
                                         .text = message->text,
                                         .x = MESSAGE_MARGIN,
                                         .y = MESSAGE_MARGIN,
                                         .width = (int16_t)(display->width() - 2 * MESSAGE_MARGIN),
                                         .height = (int16_t)(display->height() - 2 * MESSAGE_MARGIN),
                                         .align = FONT_ALIGN_LEFT,
                                         .block_align = FONT_ALIGN_CENTER,
                                         .block_vertical_align = FONT_VERTICAL_ALIGN_CENTER,
                                         .color = GxEPD_WHITE,
                                     });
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
