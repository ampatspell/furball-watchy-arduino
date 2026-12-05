#include "app.h"
#include "base/util.h"
#include "cat/cat.h"
#include "message/message.h"
#include "messages.h"
#include "sleeping/sleeping.h"

#define APP_SHOW_SLEEPING 0 // 1: the circle at the top left while the board sleeps; 0: never shown

#define APP_VIBRATION_FRAMES 5 // the cat's last frames, which it vibrates during; it goes on after them, and the message waits for it

// ms on, off, on, ...: 2 s of buzzes that get longer and closer together, then one long one
static const uint16_t s_epic_vibration[] = {100, 120, 100, 100, 150, 80, 200, 60, 300, 40, 550};

typedef enum {
  APP_PHASE_WAITING, // for face down
  APP_PHASE_ARMED,   // has been face down: waiting for face up
  APP_PHASE_CAT,     // the cat plays; it starts to vibrate before the last frames
  APP_PHASE_BUZZ,    // the cat has ended: the message waits for the vibration to end
  APP_PHASE_DONE,    // the message is shown: waiting for face down
} AppPhase;

typedef enum {
  APP_SCREEN_BLANK,   // the white the base leaves on boot
  APP_SCREEN_CAT,     // a frame of the cat
  APP_SCREEN_MESSAGE, // the message
} AppScreen;

struct App {
  BaseRef base; // not owned
  CatRef cat;
  MessageRef message;
  SleepingRef sleeping;
  AppPhase phase;
  bool did_vibrate;                 // in this play of the cat
  AppScreen screen;                 // what the panel shows under the circle
  PowerState power_state;           // as of the last update
  AccelerometerDirection direction; // as of the last update
  int message_index;                // in s_messages, of the last message shown; -1 before the first
};

// A random message from messages.h, other than the last one shown (unless there's only one).
static const char *prv_next_message(AppRef app) {
  int count = sizeof(s_messages) / sizeof(s_messages[0]);
  int index;
  if (count < 2 || app->message_index < 0) {
    index = esp_random() % count;
  } else {
    index = esp_random() % (count - 1); // one of the others: skips over the last one
    if (index >= app->message_index) {
      index++;
    }
  }
  app->message_index = index;
  return s_messages[index];
}

AppRef app_init(AppOptions options) {
  GUARD_OPTIONS(options.base, "App needs a base");
  ALLOC_REF(AppRef, app);
  app->base = options.base;
  app->message_index = -1;
  app->phase = APP_PHASE_WAITING;
  app->direction = ACCELEROMETER_DIRECTION_UNKNOWN;
  app->screen = APP_SCREEN_BLANK;
  app->power_state = POWER_STATE_AWAKE;

  app->sleeping = sleeping_init(SleepingOptions{.display = base_get_display(app->base)});
  GUARD_INIT(app->sleeping, app_deinit, app); // before the cat and the message, which draw it

  app->cat = cat_init(CatOptions{
      .display = base_get_display(app->base),
      .did_end = NULL,
      .overlay = sleeping_overlay,
      .context = app->sleeping,
  });
  GUARD_INIT(app->cat, app_deinit, app);

  app->message = message_init(MessageOptions{
      .display = base_get_display(app->base),
      .overlay = sleeping_overlay,
      .context = app->sleeping,
  });
  GUARD_INIT(app->message, app_deinit, app);

  return app;
}

// Follows the direction: starts and stops the cat and the message.
static void prv_follow(AppRef app) {
  PowerRef power = base_get_power(app->base);
  AccelerometerDirection direction = accelerometer_get_direction(base_get_accelerometer(app->base));
  bool did_turn = direction != app->direction;
  app->direction = direction;

  if (did_turn && direction == ACCELEROMETER_DIRECTION_FACE_DOWN) {
    if (app->phase == APP_PHASE_CAT) {
      cat_stop(app->cat);
    }
    vibration_stop(base_get_vibration(app->base));
    message_hide(app->message);
    app->phase = APP_PHASE_ARMED;
    LOG_INFO("App: armed");
    return;
  }

  switch (app->phase) {
  case APP_PHASE_WAITING:
  case APP_PHASE_DONE:
    break;
  case APP_PHASE_ARMED:
    if (did_turn && direction == ACCELEROMETER_DIRECTION_FACE_UP) {
      cat_play(app->cat);
      app->did_vibrate = false;
      app->screen = APP_SCREEN_CAT;
      app->phase = APP_PHASE_CAT;
      LOG_INFO("App: playing the cat");
    }
    break;
  case APP_PHASE_CAT:
    if (!app->did_vibrate && cat_get_frames_left(app->cat) <= APP_VIBRATION_FRAMES) {
      vibration_play(base_get_vibration(app->base),
                     VibrationPattern{.durations = s_epic_vibration, .count = sizeof(s_epic_vibration) / sizeof(s_epic_vibration[0])});
      app->did_vibrate = true;
      LOG_INFO("App: vibrating");
    }
    if (cat_is_playing(app->cat)) {
      power_wake(power); // not asleep between frames
      break;
    }
    app->phase = APP_PHASE_BUZZ;
    break;
  case APP_PHASE_BUZZ:
    if (vibration_is_playing(base_get_vibration(app->base))) {
      power_wake(power);
      break;
    }
    message_show(app->message, prv_next_message(app));
    app->screen = APP_SCREEN_MESSAGE;
    power_rest(power); // the message is drawn before the board sleeps
    app->phase = APP_PHASE_DONE;
    LOG_INFO("App: done");
    break;
  }
}

// Shows the circle while the board sleeps; to take it away, the screen under it is drawn again.
static void prv_follow_power(AppRef app) {
  if (!APP_SHOW_SLEEPING) {
    return;
  }
  PowerState power_state = power_get_state(base_get_power(app->base));
  if (power_state == app->power_state) {
    return;
  }
  app->power_state = power_state;
  bool is_sleeping = power_state == POWER_STATE_SLEEPING;
  sleeping_set_visible(app->sleeping, is_sleeping);
  if (is_sleeping) {
    return; // drawn on top of what's there
  }
  switch (app->screen) {
  case APP_SCREEN_BLANK:
    break; // sleeping_draw paints the corner white
  case APP_SCREEN_CAT:
    cat_redraw(app->cat);
    break;
  case APP_SCREEN_MESSAGE:
    message_redraw(app->message);
    break;
  }
}

void app_update(AppRef app) {
  if (!app) {
    return;
  }
  prv_follow(app);
  prv_follow_power(app);
  cat_update(app->cat);
}

void app_draw(AppRef app) {
  if (!app) {
    return;
  }
  cat_draw(app->cat);
  message_draw(app->message);
  sleeping_draw(app->sleeping); // only if neither drew it
}

void app_deinit(AppRef app) {
  if (!app) {
    return;
  }
  message_deinit(app->message);
  cat_deinit(app->cat);
  sleeping_deinit(app->sleeping);
  free(app);
}
