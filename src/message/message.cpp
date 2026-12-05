#include "message.h"
#include "../base/util.h"
#include <Fonts/FreeMonoBold9pt7b.h> // after Watchy.h (from display.h), which brings in the GFX library it belongs to

#define MESSAGE_FONT FreeMonoBold9pt7b
#define MESSAGE_MARGIN 8    // px on the left and right that the text keeps clear of
#define MESSAGE_MAX_LINES 8 // more are cut off
#define MESSAGE_MAX_LINE 64 // chars in a line; a longer word is cut off

typedef struct {
  const char *start; // into the text
  uint8_t length;
} MessageLine;

struct Message {
  DisplayRef display; // not owned
  DisplayOverlay overlay;
  void *context;
  const char *text; // the last shown, not owned; NULL: none yet
  bool is_dirty;    // has to be drawn
};

// The width of length chars from text, in the current font.
static uint16_t prv_measure(DisplayRef display, const char *text, uint8_t length) {
  char buffer[MESSAGE_MAX_LINE + 1];
  length = MIN(length, MESSAGE_MAX_LINE);
  memcpy(buffer, text, length);
  buffer[length] = '\0';
  int16_t x, y;
  uint16_t w, h;
  display->getTextBounds(buffer, 0, 0, &x, &y, &w, &h);
  return w;
}

// Splits text into lines that fit between the margins, at spaces and at '\n'; a word too long for a line gets a line of its own.
// Returns how many, at least 1.
static uint8_t prv_wrap(DisplayRef display, const char *text, MessageLine *lines) {
  uint16_t max_width = display->width() - 2 * MESSAGE_MARGIN;
  uint8_t count = 0;
  const char *p = text;
  while (count < MESSAGE_MAX_LINES) {
    const char *start = p;
    const char *end = p; // of the line so far
    while (*p && *p != '\n') {
      const char *word_end = p;
      while (*word_end && *word_end != ' ' && *word_end != '\n') {
        word_end++;
      }
      if (end > start && prv_measure(display, start, word_end - start) > max_width) {
        break; // the word starts the next line
      }
      end = word_end;
      p = word_end;
      while (*p == ' ') {
        p++;
      }
    }
    lines[count].start = start;
    lines[count].length = MIN(end - start, MESSAGE_MAX_LINE);
    count++;
    if (*p == '\n') {
      p++;
    } else if (!*p) {
      break;
    }
  }
  return count;
}

// Centred across the display, with its baseline at baseline.
static void prv_draw_line(DisplayRef display, const MessageLine *line, int16_t baseline) {
  char buffer[MESSAGE_MAX_LINE + 1];
  memcpy(buffer, line->start, line->length);
  buffer[line->length] = '\0';
  int16_t x, y;
  uint16_t w, h;
  display->getTextBounds(buffer, 0, 0, &x, &y, &w, &h);
  display->setCursor((display->width() - w) / 2 - x, baseline);
  display->print(buffer);
}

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
  display->setTextColor(GxEPD_WHITE);
  display->setTextWrap(false); // wraps at words itself
  display->setFont(&MESSAGE_FONT);

  MessageLine lines[MESSAGE_MAX_LINES];
  uint8_t count = prv_wrap(display, message->text, lines);
  int16_t x, y;
  uint16_t w, h;
  display->getTextBounds("Hg", 0, 0, &x, &y, &w, &h); // a line's ascent (-y) and its height with the descent (h)
  int16_t line_height = MESSAGE_FONT.yAdvance;
  int16_t top = (display->height() - ((count - 1) * line_height + h)) / 2;
  for (uint8_t i = 0; i < count; i++) {
    prv_draw_line(display, &lines[i], top - y + i * line_height);
  }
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
