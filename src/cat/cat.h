#pragma once

#include "../base/display.h"

typedef struct Cat *CatRef; // opaque: struct is only defined in cat.cpp

typedef void (*CatHandler)(void *context);

typedef struct {
  DisplayRef display;     // already set up; not owned, must outlive the cat
  CatHandler did_end;     // after the last frame (all black) is drawn; not on cat_stop; may be NULL
  DisplayOverlay overlay; // on top of every frame, before the refresh; may be NULL
  void *context;          // handed to did_end and overlay
} CatOptions;

// Plays a zoom into the cat's mouth (src/generated/bill_the_cat_ack_zoom.h, 200x200: each frame covers the whole screen), ending all
// black inside it: one frame per cat_draw.
// Draws nothing until cat_play. Returns NULL without a display, or if allocation fails. Owned by the app (app.h).
CatRef cat_init(CatOptions options);

// Starts the animation from its first frame, also while it plays. No-op for NULL.
void cat_play(CatRef cat);

// Stops the animation without calling did_end; the screen keeps the last frame drawn, and the next cat_draw puts the display to sleep.
// No-op for NULL.
void cat_stop(CatRef cat);

// True from cat_play until the last frame is drawn and did_end has run, or cat_stop. False for NULL.
bool cat_is_playing(CatRef cat);

// How many frames are still to be drawn while it plays, the one drawing now included; 0 once the last one is drawn, when it doesn't
// play, or for NULL.
uint8_t cat_get_frames_left(CatRef cat);

// Draws the last frame drawn again at the next cat_draw, also when it doesn't play (the screen still shows it), e.g. to change the
// overlay. No-op for NULL or if no frame was drawn yet.
void cat_redraw(CatRef cat);

// Call on every loop, before cat_draw: moves on to the next frame once one is drawn, and calls did_end after the last one. No-op for NULL.
void cat_update(CatRef cat);

// Call on every loop; while it plays, draws the next frame (or the last one again, after cat_redraw) and the overlay, with a partial
// refresh (the base has done the full one on boot): the zoom's frames with display_refresh_fast (display.h), the last one and redraws
// with the panel's own waveform, which cleans up their ghosting. The display stays on between frames (about 250 ms less per frame) and is
// put to sleep after the last one, after a redraw when it doesn't play, or at the first cat_draw after cat_stop. Blocks until it's done.
// No-op for NULL, or when it doesn't play and wasn't asked to redraw.
void cat_draw(CatRef cat);

void cat_deinit(CatRef cat);
