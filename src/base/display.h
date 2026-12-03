#pragma once

#include <Watchy.h>

// The Watchy library's display. The app sets it up (app.h) and passes it to the modules that draw.
typedef GxEPD2_BW<WatchyDisplay, WatchyDisplay::HEIGHT> *DisplayRef;
