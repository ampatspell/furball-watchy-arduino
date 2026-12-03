#pragma once

#include <Arduino.h>

typedef struct Buttons *ButtonsRef; // opaque: struct is only defined in buttons.cpp

typedef enum {
  BUTTON_ID_MENU,
  BUTTON_ID_BACK,
  BUTTON_ID_UP,
  BUTTON_ID_DOWN,
  BUTTON_ID_COUNT, // not a button
} ButtonId;

typedef void (*ButtonsHandler)(ButtonId id, void *context);

typedef struct {
  ButtonsHandler did_press;   // once, when a button goes down; doesn't repeat while held
  ButtonsHandler did_release; // when it comes back up
} ButtonsHandlers;

typedef struct {
  ButtonsHandlers handlers; // any may be NULL
  void *context;            // passed to the handlers
} ButtonsOptions;

// The Watchy's four buttons. Handlers run from buttons_update; see button.h for when they don't. Create only one.
// Returns NULL if allocation fails. Owned by the base (base.h).
ButtonsRef buttons_init(ButtonsOptions options);

// Call often: base_loop does, and the display's busy callback (base.cpp) while a refresh blocks the loop, so handlers
// can run in the middle of a draw: they mustn't draw. No-op for NULL.
void buttons_update(ButtonsRef buttons);

// false for NULL or an id that isn't a button.
bool buttons_is_pressed(ButtonsRef buttons, ButtonId id);

// How many times it was pressed since init; compare with an earlier count to notice presses that are already over.
// 0 for NULL or an id that isn't a button.
uint32_t buttons_get_press_count(ButtonsRef buttons, ButtonId id);

// For logs, e.g. "menu". NULL for NULL or an id that isn't a button.
const char *buttons_get_name(ButtonsRef buttons, ButtonId id);

void buttons_deinit(ButtonsRef buttons);
