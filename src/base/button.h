#pragma once

#include <Arduino.h>

typedef struct Button *ButtonRef; // opaque: struct is only defined in button.cpp

typedef void (*ButtonHandler)(ButtonRef button, void *context);

typedef struct {
  ButtonHandler did_press;   // once, when it goes down; doesn't repeat while held
  ButtonHandler did_release; // when it comes back up
} ButtonHandlers;

typedef struct {
  uint8_t pin;             // GPIO, low while pressed; e.g. MENU_BTN_PIN from Watchy.h
  const char *name;        // for logs; not copied, must outlive the button
  ButtonHandlers handlers; // any may be NULL
  void *context;           // passed to the handlers
} ButtonOptions;

// One debounced push button. Handlers run from button_update. A button already held down at init reports only its
// release. Returns NULL without a name or if allocation fails. Owned by the buttons (buttons.h), one for each.
ButtonRef button_init(ButtonOptions options);

// Call often, from buttons_update: reads the pin and calls the handlers. Presses made while something blocks the loop
// (a full display refresh takes about 2 s) are missed, unless the button is still down afterwards. No-op for NULL.
void button_update(ButtonRef button);

// false for NULL.
bool button_is_pressed(ButtonRef button);

// NULL for NULL.
const char *button_get_name(ButtonRef button);

void button_deinit(ButtonRef button);
