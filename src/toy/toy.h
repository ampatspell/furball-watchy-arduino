#pragma once

#include "../base/base.h"
#include "../messages/messages.h"

typedef struct Toy *ToyRef; // opaque: struct is only defined in toy.cpp

typedef struct {
  BaseRef base;           // its display and accelerometer have to be set up already; not owned, must outlive the toy
  MessagesRef messages;   // where the message comes from (messages_get_random); not owned, must outlive the toy
  DisplayOverlay overlay; // on top of everything the toy draws, after the circle, before the refresh; may be NULL
  void *context;          // handed to overlay
} ToyOptions;

// The cat toy. Once the watch has been face down, turning it face up plays the cat (cat.h), vibrates for 2 s
// from its last few frames on, then shows the message (message.h) and sends the board to sleep. Turning it face down stops whatever plays,
// so the next face up starts over. While the board sleeps, shows a circle at the top left (sleeping.h). Owns the cat, the message and the
// sleeping. Picks the message with messages_get_random (messages.h), from the messages it's given. Draws nothing until toy_draw. Returns
// NULL without a base or the messages, or if allocation fails. Owned by the app (app.h).
ToyRef toy_init(ToyOptions options);

// Stops whatever plays (the cat, the vibration, the message) and starts over: the next face down arms it again, also if the watch is
// face down already. For when another screen takes over the panel: the next toy_draw, once the toy is back, clears the panel white. No-op
// for NULL.
void toy_stop(ToyRef toy);

// Whether the toy's screen is blank white: from the start, and after toy_stop, until the cat plays. As of the last update; what toy_draw
// draws, not what others have drawn since. false for NULL.
bool toy_is_blank(ToyRef toy);

// State and input, no drawing. Called by the app on every loop, before toy_draw. No-op for NULL.
void toy_update(ToyRef toy);

// Draws what changed since the last call, if anything. Called by the app on every loop. No-op for NULL.
void toy_draw(ToyRef toy);

void toy_deinit(ToyRef toy);
