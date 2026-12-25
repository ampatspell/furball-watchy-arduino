#include "app.h"
#include "base/util.h"
#include "charging_label/charging_label.h"
#include "messages/messages.h"
#include "power_label/power_label.h"
#include "toy/toy.h"

#define APP_SHOW_MESSAGES 1    // 1: the back button switches between the toy and the messages screen; 0: only the toy, back does nothing
#define APP_SHOW_POWER_LABEL 0 // 1: "ON" or "OFF" at the top right, for whether the power is awake (power_label.h); 0: never shown
#define APP_CLEAR_AFTER_MS (60 * 1000UL) // sleeping this long clears the screen: back to the toy, blank

typedef enum {
  APP_MODE_TOY,      // the toy plays when the watch turns
  APP_MODE_MESSAGES, // a message; up and down go through them
} AppMode;

struct App {
  BaseRef base; // not owned
  ToyRef toy;
  MessagesRef messages;
  ChargingLabelRef charging_label;
  PowerLabelRef power_label; // NULL unless APP_SHOW_POWER_LABEL
  AppMode mode;
  uint32_t press_counts[BUTTON_ID_COUNT]; // as of the last update
  bool did_clear;                         // in this sleep: the screen has been cleared after APP_CLEAR_AFTER_MS
  bool has_timer;                         // the power's timer is set for the clear
};

// The toy's and the messages' overlay, with the app as its context: the labels.
static void prv_overlay(DisplayRef display, void *context) {
  AppRef app = (AppRef)context;
  power_label_overlay(display, app->power_label); // draws nothing for NULL
  charging_label_overlay(display, app->charging_label);
}

AppRef app_init(AppOptions options) {
  GUARD_OPTIONS(options.base, "App needs a base");
  ALLOC_REF(AppRef, app);
  app->base = options.base;
  app->mode = APP_MODE_TOY;

  ButtonsRef buttons = base_get_buttons(app->base);
  for (int id = 0; id < BUTTON_ID_COUNT; id++) {
    app->press_counts[id] = buttons_get_press_count(buttons, (ButtonId)id);
  }

  // The labels before the messages and the toy, which draw them
  app->charging_label = charging_label_init(ChargingLabelOptions{.display = base_get_display(app->base)});
  GUARD_INIT(app->charging_label, app_deinit, app);

  if (APP_SHOW_POWER_LABEL) {
    app->power_label = power_label_init(PowerLabelOptions{
        .display = base_get_display(app->base),
        .power = base_get_power(app->base),
    });
    GUARD_INIT(app->power_label, app_deinit, app);
  }

  app->messages = messages_init(MessagesOptions{
      .display = base_get_display(app->base),
      .overlay = prv_overlay,
      .context = app,
  });
  GUARD_INIT(app->messages, app_deinit, app);

  app->toy = toy_init(ToyOptions{
      .base = app->base,
      .messages = app->messages,
      .overlay = prv_overlay,
      .context = app,
  }); // after the messages, which it uses
  GUARD_INIT(app->toy, app_deinit, app);

  return app;
}

// Whether the button was pressed since the last call for it; a press that started and ended during a refresh counts too.
static bool prv_did_press(AppRef app, ButtonId id) {
  uint32_t count = buttons_get_press_count(base_get_buttons(app->base), id);
  bool did_press = count != app->press_counts[id];
  app->press_counts[id] = count;
  return did_press;
}

static void prv_set_mode(AppRef app, AppMode mode) {
  if (mode == app->mode) {
    return;
  }
  app->mode = mode;
  switch (mode) {
  case APP_MODE_TOY:
    LOG_INFO("App: toy");
    break;
  case APP_MODE_MESSAGES:
    LOG_INFO("App: messages");
    toy_stop(app->toy);
    messages_show(app->messages);
    break;
  }
}

// Sets the power's timer for the clear, or takes it away; the board doesn't wake on a timer otherwise.
static void prv_set_timer(AppRef app, bool has_timer, uint32_t ms) {
  if (has_timer == app->has_timer) {
    return;
  }
  app->has_timer = has_timer;
  power_set_timer(base_get_power(app->base), has_timer ? ms : 0);
}

// Once the board has slept for APP_CLEAR_AFTER_MS, goes back to the toy and stops it, which clears the panel white at the next draw;
// the board sleeps on. Once per sleep; the power's timer wakes the board for it, then no more.
static void prv_follow_power(AppRef app) {
  PowerRef power = base_get_power(app->base);
  if (power_get_state(power) != POWER_STATE_SLEEPING) { // not by power_get_sleeping_ms: 0 too in the ms it goes to sleeping
    app->did_clear = false;
    prv_set_timer(app, false, 0);
    return;
  }
  uint32_t sleeping_ms = power_get_sleeping_ms(power);
  if (app->did_clear) {
    return;
  }
  if (sleeping_ms < APP_CLEAR_AFTER_MS) {
    prv_set_timer(app, true, APP_CLEAR_AFTER_MS - sleeping_ms);
    return;
  }
  app->did_clear = true;
  prv_set_timer(app, false, 0);
  LOG_INFO("App: slept for %lu s, clearing the screen", (unsigned long)(sleeping_ms / 1000));
  prv_set_mode(app, APP_MODE_TOY);
  toy_stop(app->toy);
}

void app_update(AppRef app) {
  if (!app) {
    return;
  }
  bool did_press_back = prv_did_press(app, BUTTON_ID_BACK);
  bool did_press_up = prv_did_press(app, BUTTON_ID_UP);
  bool did_press_down = prv_did_press(app, BUTTON_ID_DOWN);

  if (APP_SHOW_MESSAGES && did_press_back) {
    prv_set_mode(app, app->mode == APP_MODE_TOY ? APP_MODE_MESSAGES : APP_MODE_TOY);
  }

  switch (app->mode) {
  case APP_MODE_TOY:
    toy_update(app->toy);
    break;
  case APP_MODE_MESSAGES:
    if (did_press_up) {
      messages_previous(app->messages);
    }
    if (did_press_down) {
      messages_next(app->messages);
    }
    break;
  }
  prv_follow_power(app); // last: the toy may have sent the board to sleep, which sleeps at the end of this loop, with the timer set
  // Only on the blank screen, not over the cat or a message; after the toy's update and the clear, which change that
  bool is_blank = app->mode == APP_MODE_TOY && toy_is_blank(app->toy);
  charging_label_set_visible(app->charging_label, is_blank && power_is_charging(base_get_power(app->base)));
  power_label_update(app->power_label);
}

void app_draw(AppRef app) {
  if (!app) {
    return;
  }
  switch (app->mode) {
  case APP_MODE_TOY:
    toy_draw(app->toy);
    break;
  case APP_MODE_MESSAGES:
    messages_draw(app->messages);
    break;
  }
  charging_label_draw(app->charging_label); // only if neither drew it
  power_label_draw(app->power_label);       // "
}

void app_deinit(AppRef app) {
  if (!app) {
    return;
  }
  toy_deinit(app->toy);
  messages_deinit(app->messages);
  power_label_deinit(app->power_label);
  charging_label_deinit(app->charging_label);
  free(app);
}
