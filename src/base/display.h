#pragma once

#include <Watchy.h>

// The Watchy library's display. The base sets it up (base.h) and passes it to the modules that draw.
typedef GxEPD2_BW<WatchyDisplay, WatchyDisplay::HEIGHT> *DisplayRef;

// Draws on top of what a module has drawn, before it refreshes the panel (e.g. an indicator). Draws into the buffer only: no refresh.
typedef void (*DisplayOverlay)(DisplayRef display, void *context);

// Like display->display(true) (a partial refresh from the buffer), but with a short waveform loaded into the panel's controller instead
// of its built-in one: about half the time, with more ghosting (traces of the previous picture). For animation frames that follow each
// other; draw the last picture with display(true) or a full refresh, which use the built-in waveform again. Leaves the panel on: call
// powerOff() and hibernate() when done. No-op for NULL.
void display_refresh_fast(DisplayRef display);
