#include "app.h"
#include "base/util.h"
#include "messages/messages.h"
#include "toy/toy.h"

#define APP_SHOW_MESSAGES 1 // 1: the back button switches between the toy and the messages screen; 0: only the toy, back does nothing
#define APP_CLEAR_AFTER_MS (15 * 60 * 1000UL) // sleeping this long clears the screen: back to the toy, blank

typedef enum {
  APP_MODE_TOY,      // the toy plays when the watch turns
  APP_MODE_MESSAGES, // a message; up and down go through them
} AppMode;

struct App {
  BaseRef base; // not owned
  ToyRef toy;
  MessagesRef messages;
  AppMode mode;
  uint32_t press_counts[BUTTON_ID_COUNT]; // as of the last update
  bool did_clear;                         // in this sleep: the screen has been cleared after APP_CLEAR_AFTER_MS
};

AppRef app_init(AppOptions options) {
  GUARD_OPTIONS(options.base, "App needs a base");
  ALLOC_REF(AppRef, app);
  app->base = options.base;
  app->mode = APP_MODE_TOY;

  ButtonsRef buttons = base_get_buttons(app->base);
  for (int id = 0; id < BUTTON_ID_COUNT; id++) {
    app->press_counts[id] = buttons_get_press_count(buttons, (ButtonId)id);
  }

  app->messages = messages_init(MessagesOptions{.display = base_get_display(app->base)});
  GUARD_INIT(app->messages, app_deinit, app);

  app->toy = toy_init(ToyOptions{.base = app->base, .messages = app->messages}); // after the messages, which it uses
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

// Once the board has slept for APP_CLEAR_AFTER_MS, goes back to the toy and stops it, which clears the panel white at the next draw;
// the board sleeps on. Once per sleep.
static void prv_follow_power(AppRef app) {
  uint32_t sleeping_ms = power_get_sleeping_ms(base_get_power(app->base));
  if (sleeping_ms == 0) {
    app->did_clear = false;
    return;
  }
  if (app->did_clear || sleeping_ms < APP_CLEAR_AFTER_MS) {
    return;
  }
  app->did_clear = true;
  LOG_INFO("App: slept for %lu s, clearing the screen", (unsigned long)(sleeping_ms / 1000));
  prv_set_mode(app, APP_MODE_TOY);
  toy_stop(app->toy);
}

void app_update(AppRef app) {
  if (!app) {
    return;
  }
  prv_follow_power(app);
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
}

void app_deinit(AppRef app) {
  if (!app) {
    return;
  }
  toy_deinit(app->toy);
  messages_deinit(app->messages);
  free(app);
}
