#include "buttons.h"
#include "button.h"
#include "util.h"
#include <Watchy.h> // button pins

struct Buttons {
  ButtonsOptions options;
  ButtonRef buttons[BUTTON_ID_COUNT]; // by ButtonId
};

static const struct {
  uint8_t pin;
  const char *name;
} s_definitions[BUTTON_ID_COUNT] = {
    // in ButtonId order
    {MENU_BTN_PIN, "menu"},
    {BACK_BTN_PIN, "back"},
    {UP_BTN_PIN, "up"},
    {DOWN_BTN_PIN, "down"},
};

static ButtonRef prv_get_button(ButtonsRef buttons, ButtonId id) {
  if (!buttons || id < 0 || id >= BUTTON_ID_COUNT) {
    return NULL;
  }
  return buttons->buttons[id];
}

static void prv_call(ButtonsRef buttons, ButtonsHandler handler, ButtonRef button) {
  if (!handler) {
    return;
  }
  for (int i = 0; i < BUTTON_ID_COUNT; i++) {
    if (buttons->buttons[i] == button) {
      handler((ButtonId)i, buttons->options.context);
      return;
    }
  }
}

static void prv_did_press(ButtonRef button, void *context) {
  ButtonsRef buttons = (ButtonsRef)context;
  prv_call(buttons, buttons->options.handlers.did_press, button);
}

static void prv_did_release(ButtonRef button, void *context) {
  ButtonsRef buttons = (ButtonsRef)context;
  prv_call(buttons, buttons->options.handlers.did_release, button);
}

ButtonsRef buttons_init(ButtonsOptions options) {
  ALLOC_REF(ButtonsRef, buttons);
  buttons->options = options;
  for (int i = 0; i < BUTTON_ID_COUNT; i++) {
    buttons->buttons[i] = button_init(ButtonOptions{
        .pin = s_definitions[i].pin,
        .name = s_definitions[i].name,
        .handlers =
            ButtonHandlers{
                .did_press = prv_did_press,
                .did_release = prv_did_release,
            },
        .context = buttons,
    });
    GUARD_INIT(buttons->buttons[i], buttons_deinit, buttons);
  }
  return buttons;
}

void buttons_update(ButtonsRef buttons) {
  if (!buttons) {
    return;
  }
  for (int i = 0; i < BUTTON_ID_COUNT; i++) {
    button_update(buttons->buttons[i]);
  }
}

bool buttons_is_pressed(ButtonsRef buttons, ButtonId id) {
  return button_is_pressed(prv_get_button(buttons, id));
}

uint32_t buttons_get_press_count(ButtonsRef buttons, ButtonId id) {
  return button_get_press_count(prv_get_button(buttons, id));
}

const char *buttons_get_name(ButtonsRef buttons, ButtonId id) {
  return button_get_name(prv_get_button(buttons, id));
}

void buttons_deinit(ButtonsRef buttons) {
  if (!buttons) {
    return;
  }
  for (int i = BUTTON_ID_COUNT - 1; i >= 0; i--) {
    button_deinit(buttons->buttons[i]);
  }
  free(buttons);
}
