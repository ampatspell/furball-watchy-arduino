#include "toy.h"
#include "../base/util.h"
#include "../cat/cat.h"
#include "../message/message.h"
#include "../messages/messages.h"
#include "../sleeping/sleeping.h"

#define TOY_SHOW_SLEEPING 0 // 1: the circle at the top left while the board sleeps; 0: never shown

#define TOY_VIBRATION_FRAMES 5 // the cat's last frames, which it vibrates during; it goes on after them, and the message waits for it

// ms on, off, on, ...: 2 s of buzzes that get longer and closer together, then one long one
static const uint16_t s_epic_vibration[] = {100, 120, 100, 100, 150, 80, 200, 60, 300, 40, 550};

typedef enum {
  TOY_PHASE_WAITING, // for face down
  TOY_PHASE_ARMED,   // has been face down: waiting for face up
  TOY_PHASE_CAT,     // the cat plays; it starts to vibrate before the last frames
  TOY_PHASE_BUZZ,    // the cat has ended: the message waits for the vibration to end
  TOY_PHASE_DONE,    // the message is shown: waiting for face down
} ToyPhase;

typedef enum {
  TOY_SCREEN_BLANK,   // the white the base leaves on boot
  TOY_SCREEN_CAT,     // a frame of the cat
  TOY_SCREEN_MESSAGE, // the message
} ToyScreen;

struct Toy {
  BaseRef base;           // not owned
  MessagesRef messages;   // not owned
  DisplayOverlay overlay; // the app's, on top of the circle; may be NULL
  void *context;          // handed to overlay
  CatRef cat;
  MessageRef message;
  SleepingRef sleeping;
  ToyPhase phase;
  bool did_vibrate;                 // in this play of the cat
  ToyScreen screen;                 // what the panel shows under the circle
  bool should_clear;                // the panel has to be cleared white at the next draw: someone else drew on it
  PowerState power_state;           // as of the last update
  AccelerometerDirection direction; // as of the last update
};

// The cat's and the message's overlay, with the toy as its context: the circle, then the app's overlay.
static void prv_overlay(DisplayRef display, void *context) {
  ToyRef toy = (ToyRef)context;
  sleeping_overlay(display, toy->sleeping);
  if (toy->overlay) {
    toy->overlay(display, toy->context);
  }
}

ToyRef toy_init(ToyOptions options) {
  GUARD_OPTIONS(options.base && options.messages, "Toy needs a base and the messages");
  ALLOC_REF(ToyRef, toy);
  toy->base = options.base;
  toy->messages = options.messages;
  toy->overlay = options.overlay;
  toy->context = options.context;
  toy->phase = TOY_PHASE_WAITING;
  toy->direction = ACCELEROMETER_DIRECTION_UNKNOWN;
  toy->screen = TOY_SCREEN_BLANK;
  toy->power_state = POWER_STATE_AWAKE;

  toy->sleeping = sleeping_init(SleepingOptions{.display = base_get_display(toy->base)});
  GUARD_INIT(toy->sleeping, toy_deinit, toy); // before the cat and the message, which draw it

  toy->cat = cat_init(CatOptions{
      .display = base_get_display(toy->base),
      .did_end = NULL,
      .overlay = prv_overlay,
      .context = toy,
  });
  GUARD_INIT(toy->cat, toy_deinit, toy);

  toy->message = message_init(MessageOptions{
      .display = base_get_display(toy->base),
      .overlay = prv_overlay,
      .context = toy,
  });
  GUARD_INIT(toy->message, toy_deinit, toy);

  return toy;
}

// Stops the cat, the vibration and the message, whatever plays.
static void prv_stop(ToyRef toy) {
  if (toy->phase == TOY_PHASE_CAT) {
    cat_stop(toy->cat);
  }
  vibration_stop(base_get_vibration(toy->base));
  message_hide(toy->message);
}

// Follows the direction: starts and stops the cat and the message.
static void prv_follow(ToyRef toy) {
  PowerRef power = base_get_power(toy->base);
  AccelerometerDirection direction = accelerometer_get_direction(base_get_accelerometer(toy->base));
  bool did_turn = direction != toy->direction;
  toy->direction = direction;

  if (did_turn && direction == ACCELEROMETER_DIRECTION_FACE_DOWN) {
    prv_stop(toy);
    toy->phase = TOY_PHASE_ARMED;
    LOG_INFO("Toy: armed");
    return;
  }

  switch (toy->phase) {
  case TOY_PHASE_WAITING:
  case TOY_PHASE_DONE:
    break;
  case TOY_PHASE_ARMED:
    if (did_turn && direction == ACCELEROMETER_DIRECTION_FACE_UP) {
      cat_play(toy->cat);
      toy->did_vibrate = false;
      toy->screen = TOY_SCREEN_CAT;
      toy->phase = TOY_PHASE_CAT;
      LOG_INFO("Toy: playing the cat");
    }
    break;
  case TOY_PHASE_CAT:
    if (!toy->did_vibrate && cat_get_frames_left(toy->cat) <= TOY_VIBRATION_FRAMES) {
      vibration_play(base_get_vibration(toy->base), VibrationPattern{
                                                        .durations = s_epic_vibration,
                                                        .count = sizeof(s_epic_vibration) / sizeof(s_epic_vibration[0]),
                                                    });
      toy->did_vibrate = true;
      LOG_INFO("Toy: vibrating");
    }
    if (cat_is_playing(toy->cat)) {
      power_wake(power); // not asleep between frames
      break;
    }
    toy->phase = TOY_PHASE_BUZZ;
    break;
  case TOY_PHASE_BUZZ:
    if (vibration_is_playing(base_get_vibration(toy->base))) {
      power_wake(power);
      break;
    }
    message_show(toy->message, messages_get_random(toy->messages));
    toy->screen = TOY_SCREEN_MESSAGE;
    power_rest(power); // the message is drawn before the board sleeps
    toy->phase = TOY_PHASE_DONE;
    LOG_INFO("Toy: done");
    break;
  }
}

// Shows the circle while the board sleeps; to take it away, the screen under it is drawn again.
static void prv_follow_power(ToyRef toy) {
  if (!TOY_SHOW_SLEEPING) {
    return;
  }
  PowerState power_state = power_get_state(base_get_power(toy->base));
  if (power_state == toy->power_state) {
    return;
  }
  toy->power_state = power_state;
  bool is_sleeping = power_state == POWER_STATE_SLEEPING;
  sleeping_set_visible(toy->sleeping, is_sleeping);
  if (is_sleeping) {
    return; // drawn on top of what's there
  }
  switch (toy->screen) {
  case TOY_SCREEN_BLANK:
    break; // sleeping_draw paints the corner white
  case TOY_SCREEN_CAT:
    cat_redraw(toy->cat);
    break;
  case TOY_SCREEN_MESSAGE:
    message_redraw(toy->message);
    break;
  }
}

void toy_stop(ToyRef toy) {
  if (!toy) {
    return;
  }
  prv_stop(toy);
  toy->phase = TOY_PHASE_WAITING;
  toy->direction = ACCELEROMETER_DIRECTION_UNKNOWN; // already face down at the next update arms it
  toy->screen = TOY_SCREEN_BLANK;
  toy->should_clear = true; // someone else draws on the panel now; cleared when the toy draws again
  LOG_INFO("Toy: stopped");
}

bool toy_is_blank(ToyRef toy) {
  return toy && toy->screen == TOY_SCREEN_BLANK;
}

void toy_update(ToyRef toy) {
  if (!toy) {
    return;
  }
  prv_follow(toy);
  prv_follow_power(toy);
  cat_update(toy->cat);
}

// Clears the panel white after toy_stop, with the circle on top if it's shown, and the app's overlay.
static void prv_clear(ToyRef toy) {
  if (!toy->should_clear) {
    return;
  }
  toy->should_clear = false;
  DisplayRef display = base_get_display(toy->base);
  display->setFullWindow();
  display->fillScreen(GxEPD_WHITE);
  prv_overlay(display, toy);
  display->display(true); // partial: the base cleared the panel with a full refresh on boot
  display->powerOff();    // before hibernate, or the library takes the panel to be on at the next partial refresh
  display->hibernate();
  LOG_INFO("Toy: cleared");
}

void toy_draw(ToyRef toy) {
  if (!toy) {
    return;
  }
  prv_clear(toy);
  cat_draw(toy->cat);
  message_draw(toy->message);
  sleeping_draw(toy->sleeping); // only if neither drew it
}

void toy_deinit(ToyRef toy) {
  if (!toy) {
    return;
  }
  message_deinit(toy->message);
  cat_deinit(toy->cat);
  sleeping_deinit(toy->sleeping);
  free(toy);
}
