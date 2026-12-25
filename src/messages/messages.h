#pragma once

#include "../base/display.h"

typedef struct Messages *MessagesRef; // opaque: struct is only defined in messages.cpp

typedef struct {
  DisplayRef display;     // already set up; not owned, must outlive the messages
  DisplayOverlay overlay; // on top of every message, before the refresh; may be NULL
  void *context;          // handed to overlay
} MessagesOptions;

// How many messages there are (src/messages.h); always at least 1.
int messages_get_count(void);

// The message at index, a literal that lives as long as the board runs. NULL if index is out of range.
const char *messages_get_text(int index);

// A random message, other than the one this returned last time (unless there's only one). NULL for NULL.
const char *messages_get_random(MessagesRef messages);

// One of the messages at a time, drawn with the message module (message.h), starting with the first. Draws nothing until messages_show.
// Returns NULL without a display, or if allocation fails. Owned by the app (app.h).
MessagesRef messages_init(MessagesOptions options);

// Draws the current message at the next messages_draw, e.g. when the screen comes back to it. No-op for NULL.
void messages_show(MessagesRef messages);

// The next or the previous message, wrapping around at the ends; drawn at the next messages_draw. No-op for NULL.
void messages_next(MessagesRef messages);
void messages_previous(MessagesRef messages);

// Call on every loop while the messages are on screen; draws only after messages_show, _next or _previous. Blocks until it's done.
// No-op for NULL.
void messages_draw(MessagesRef messages);

void messages_deinit(MessagesRef messages);
