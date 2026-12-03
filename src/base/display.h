#pragma once

#include <Watchy.h>

// The Watchy library's display. The base sets it up (base.h) and passes it to the modules that draw.
typedef GxEPD2_BW<WatchyDisplay, WatchyDisplay::HEIGHT> *DisplayRef;
