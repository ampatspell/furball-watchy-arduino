#pragma once

#include "../base/display.h"

typedef struct Message *MessageRef; // opaque: struct is only defined in message.cpp

typedef struct {
  DisplayRef display;     // already set up; not owned, must outlive the message
  DisplayOverlay overlay; // on top of the text, before the refresh; may be NULL
  void *context;          // handed to overlay
} MessageOptions;

// Text in white on a black screen in the 10x21 px font (font.h), wrapped at spaces (and at '\n') to fit inside 8 px margins, the
// lines left-aligned in a block as wide as the longest, and the block centred on the screen. At most 8 lines; more is cut off. Draws
// nothing until message_show. Returns NULL without a display, or if allocation fails. Owned by the toy (toy.h) or the messages
// (messages.h), each its own.
MessageRef message_init(MessageOptions options);

// Draws the text at the next message_draw, even if it's the one shown. text has to outlive the message (a literal);
// NULL hides it. No-op for NULL.
void message_show(MessageRef message, const char *text);

// Draws nothing more; the screen keeps what's on it. No-op for NULL.
void message_hide(MessageRef message);

// Draws the last text shown again at the next message_draw, also after message_hide (the screen still shows it), e.g. to change the
// overlay. No-op for NULL or if nothing was shown yet.
void message_redraw(MessageRef message);

// Call on every loop; draws only after message_show or message_redraw, with the overlay, with a partial refresh (the base has done the full
// one on boot), then puts the display to sleep. Blocks until it's done. No-op for NULL.
void message_draw(MessageRef message);

void message_deinit(MessageRef message);
