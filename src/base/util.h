#pragma once

#include "log.h"
#include <Arduino.h>

// To Serial and to the log that a reset keeps (log.h)
#define LOG_ERROR(fmt, ...) log_write('E', fmt, ##__VA_ARGS__)
#define LOG_INFO(fmt, ...) log_write('I', fmt, ##__VA_ARGS__)

#define GUARD_NOT_NULL(ptr, fmt, ...)                                                                                                      \
  do {                                                                                                                                     \
    if (!(ptr)) {                                                                                                                          \
      LOG_ERROR(fmt, ##__VA_ARGS__);                                                                                                       \
      return NULL;                                                                                                                         \
    }                                                                                                                                      \
  } while (0)

// At the top of an _init: unless the options are `valid`, logs fmt and returns NULL. `valid` is what good options
// look like, e.g. GUARD_OPTIONS(options.device && options.cat, "Feeder needs a device and a cat").
#define GUARD_OPTIONS(valid, fmt, ...)                                                                                                     \
  do {                                                                                                                                     \
    if (!(valid)) {                                                                                                                        \
      LOG_ERROR(fmt, ##__VA_ARGS__);                                                                                                       \
      return NULL;                                                                                                                         \
    }                                                                                                                                      \
  } while (0)

// In an _init: declares `ref` of type `type` (a <Name>Ref) pointing at a new, zeroed struct; logs and returns NULL
// from the _init if there's no memory. It declares a variable, so use it as a statement of its own.
#define ALLOC_REF(type, ref)                                                                                                               \
  type ref = (type)calloc(1, sizeof(*ref));                                                                                                \
  GUARD_NOT_NULL(ref, "Failed to allocate " #ref)

// In an _init, after something it creates: unless `valid`, calls deinit(ref) and returns NULL from the _init. The
// struct is zeroed (ALLOC_REF) and every _deinit takes NULL, so deinit frees just what was created so far. Logs nothing
// (the failed _init has), e.g. GUARD_INIT(game->cat, game_deinit, game).
#define GUARD_INIT(valid, deinit, ref)                                                                                                     \
  do {                                                                                                                                     \
    if (!(valid)) {                                                                                                                        \
      deinit(ref);                                                                                                                         \
      return NULL;                                                                                                                         \
    }                                                                                                                                      \
  } while (0)

#ifndef MIN
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#endif

#ifndef MAX
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#endif

#ifndef CLAMP
#define CLAMP(v, lo, hi) MIN(MAX(v, lo), hi)
#endif
