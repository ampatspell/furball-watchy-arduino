#include "button.h"
#include "util.h"

#define DEBOUNCE_MS 20 // the pin has to keep its new level this long to count

struct Button {
  ButtonOptions options;
  bool is_pressed; // debounced
  uint32_t press_count;
  bool was_down;       // the pin at the last update
  uint32_t changed_ms; // when the pin last changed
};

static bool prv_is_down(ButtonRef button) {
  return digitalRead(button->options.pin) == LOW;
}

ButtonRef button_init(ButtonOptions options) {
  GUARD_OPTIONS(options.name, "Button needs a name");
  ALLOC_REF(ButtonRef, button);
  button->options = options;
  pinMode(options.pin, INPUT_PULLUP);
  delayMicroseconds(50); // let the pull-up settle before the first read
  button->was_down = prv_is_down(button);
  button->is_pressed = button->was_down;
  button->changed_ms = millis();
  return button;
}

void button_update(ButtonRef button) {
  if (!button) {
    return;
  }
  uint32_t now = millis();
  bool is_down = prv_is_down(button);
  if (is_down != button->was_down) {
    button->was_down = is_down;
    button->changed_ms = now;
    return;
  }
  if (is_down == button->is_pressed || now - button->changed_ms < DEBOUNCE_MS) {
    return;
  }
  button->is_pressed = is_down;
  if (is_down) {
    button->press_count++;
  }
  ButtonHandler handler = is_down ? button->options.handlers.did_press : button->options.handlers.did_release;
  if (handler) {
    handler(button, button->options.context);
  }
}

bool button_is_pressed(ButtonRef button) {
  return button ? button->is_pressed : false;
}

uint32_t button_get_press_count(ButtonRef button) {
  return button ? button->press_count : 0;
}

const char *button_get_name(ButtonRef button) {
  return button ? button->options.name : NULL;
}

void button_deinit(ButtonRef button) {
  if (!button) {
    return;
  }
  free(button);
}
