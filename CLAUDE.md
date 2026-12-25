# watchy

Arduino sketch for the **Watchy V3** (ESP32-S3, 8 MB flash, 1.54" 200x200 e-paper). Board: `esp32:esp32:esp32s3` (the generic ESP32S3 Dev Module; the Watchy library takes it to mean V3 and picks the pins from it), library: Watchy, which brings in GxEPD2 and Adafruit GFX.

## Build

`arduino-cli` isn't on PATH; use the one bundled with the Arduino IDE. Board, options and port are in `.vscode/arduino.yaml`:

```bash
"/Applications/Arduino IDE.app/Contents/Resources/app/lib/backend/resources/arduino-cli" compile \
  --fqbn "esp32:esp32:esp32s3:$(sed -n 's/^configuration: //p' .vscode/arduino.yaml)" \
  --build-path build .
```

`tools/upload.sh` (VS Code task "Upload and monitor") builds and uploads, then runs `arduino-cli monitor` at 115200 in the terminal. It stops a previous run's monitor first; the VS Code Serial Monitor tab has to be stopped by hand before uploading (the extension doesn't release the port). The monitor needs a terminal: started in the background without one it shows no log.

### Serial logs

`LOG_*` go over USB, so `USBMode=hwcdc` and `CDCOnBoot=cdc` have to stay in `.vscode/arduino.yaml`. `base_init` starts Serial and waits up to 2 s (`SERIAL_WAIT_MS`) for USB, so the first lines aren't lost; without USB, boot takes those 2 s longer. After boot it logs button presses and releases, the accelerometer's direction changes and its problems (bus errors, FIFO overflows, the pin staying raised), USB being plugged in and out, and a status line every minute (`STATUS_MS`, base.cpp: power state, battery, how many times it slept and what woke it, the accelerometer's pin); it doesn't log each light sleep, which a worn watch's movements wake often.

`LOG_*` also write each line, with the seconds since boot, into a 16 KB buffer that a reset doesn't clear (`src/base/log.cpp`, `__NOINIT_ATTR`), so what happened without USB, while the board really slept, can be read later: type `l` in the monitor and it prints the buffer. Only a power loss clears it; each boot adds a `--- boot, reset reason N ---` line.

## Display

The base sets up the library's display (`Watchy::display`, a `GxEPD2_BW`) with `epd2.initWatchy()`. Modules that draw take it as a `DisplayRef` (`src/base/display.h`) in their options, not the base or the app, and don't set it up themselves. `base_get_display(base)` returns it to code that holds the base, like the app. Don't call `Watchy::init()`: it draws the library's own watch face and then deep-sleeps, so it never returns.

- `base_init` sets its own `epd2.setBusyCallback` before `initWatchy()`; keep it. It runs while a refresh blocks the loop and keeps reading the buttons, so button handlers can run in the middle of a draw and mustn't draw. The library's default callback light-sleeps while the panel is busy, which cuts off USB; after a USB upload the sketch went silent in the first refresh and the screen stayed blank.
- A full refresh (`display(false)`) blocks for about 2 s (2063 ms measured). If it takes a few ms, the panel isn't getting the commands.
- A partial refresh (`display(true)`) is faster and doesn't flash; the first draw after boot has to be a full one, so `base_init` clears the panel with one right after `initWatchy()`, and modules draw with partial refreshes.
- `display_refresh_fast` (display.h) is a partial refresh with a short waveform of its own (from Waveshare's driver for the same panel) instead of the panel's built-in one: faster, with more ghosting. It reaches into the library's protected commands and its private buffer (comments in display.cpp). The cat uses it for the zoom's frames and draws the last one with `display(true)`, which loads the built-in waveform again.
- `hibernate()` puts the panel to sleep after drawing; the picture stays. Call `powerOff()` first: after a partial refresh the library otherwise takes the sleeping panel to be on, and the next partial refresh goes nowhere.

## Accelerometer

The BMA423 is on I2C (`Wire`, pins `WATCHY_V3_SDA`/`SCL`, started by the base at 400 kHz, `I2C_HZ`; it's the only device on the bus). `accelerometer.cpp` uses the library's C driver (`bma423.h`, `struct bma4_dev`) directly, not its `BMA423` class or its global `sensor`; the setup copies `Watchy::_bmaConfig`. It polls every 100 ms; a direction counts once it has been read for `ACCELEROMETER_DIRECTION_HOLD_MS` (a bump flipped it for one read, which woke the board), and a read with no axis at `ACCELEROMETER_DIRECTION_MIN_MG` keeps the last one. The interrupt status is latched, so events between polls aren't lost. Only the sensor's any-motion feature raises the interrupt pin (`ACC_INT_1_PIN`, active high, until read; `ACCELEROMETER_MOTION_*`), which wakes the board from light sleep: steps and tilts are polled, and a FIFO watermark used to wake it 4 times a second. `accelerometer_update` reads everything at once while it's high, or the board would wake again straight away. While the power is sleeping, the base sets it to low power (`accelerometer_set_low_power`: 50 Hz, duty-cycled with advanced power save, no FIFO, so no taps); with advanced power save on, the sensor needs 450 us between writes, so `prv_set_power` writes while it's off. A turn seen on a motion wake keeps the board up (`accelerometer_is_busy`) until it has been held, since nothing else wakes it once the watch lies still. Taps aren't the sensor's: its tap feature does single or double taps, not both, and in single mode it took a double tap for a step. Awake, the sensor queues its samples (200 Hz) in its FIFO, `accelerometer_update` reads them every 20 ms, and a sharp change between two samples is a tap; the thresholds are `ACCELEROMETER_TAP_*` at the top of the file. Don't name a type `Accel`: the library's `bma.h` already has `typedef struct bma4_accel Accel`. A reset in the middle of a read can leave the sensor holding SDA low, so the base clocks the bus free before `Wire.begin`, and the setup tries `ACCELEROMETER_INIT_TRIES` times. If the sensor still doesn't answer, the base logs it and goes on without it (`base_get_accelerometer` returns NULL).

## Font

Modules draw text with `src/font/font.h`: `font_draw` for text wrapped in a box, with the lines aligned in their block and the block aligned in the box; `font_draw_text` for one line; `font_wrap_text`, `font_get_lines_width` and `font_draw_lines` underneath, to lay out lines some other way. The font is antialiased; the panel is black and white, so the font module colours a glyph's pixels where it covers them well and dithers the edges.

`tools/font/font.py` (from the timetable project) renders the glyphs listed in `tools/font/glyphs.txt` in Ubuntu Mono Regular, 20 px, to `tools/font/font-10x21.png`, and writes the same pixels to `src/generated/font_10x21.h`; don't edit either. To add a character, add it to `glyphs.txt` (line breaks and spaces there don't count) and run `./tools/font/font.py`. It needs `uv` and the font in `~/Library/Fonts`. `❤` isn't in Ubuntu Mono: it comes from macOS's Menlo Regular, scaled to the cell's width. The font doesn't have every ASCII character (no `/`, for example): the font module draws those as `?`. Only `font.cpp` includes the generated file.

## Sleep

`src/base/power.cpp` owns the board's sleep: light sleep only, never deep sleep (it restarts the board and loses RAM), and don't call library functions that sleep (`Watchy::init()`, `Watchy::deepSleep()`, the display's default busy callback). The board is awake until nothing happens for `IDLE_MS` (base.cpp): buttons and turns call `power_wake`; the base doesn't handle steps, tilts or taps, so they don't. Then it's sleeping: at the end of each `base_loop`, `power_sleep` light-sleeps until a button, the accelerometer's interrupt pin (the watch moved), USB being plugged in, or the timer (`power_set_timer`, which only the app's clear after a minute of sleep sets; after it, nothing wakes a still watch, and the status log waits for the next wake); the timer isn't used for the motor, so it doesn't light-sleep while the motor vibrates (`vibration_is_playing`), or the motor would stay on until the next wake. RAM, `millis` and the sensors keep going, and the loop runs on after the wake, so state still lives in RAM; most wakes (the accelerometer's, when the watch moves) only read the sensor and sleep again. Light sleep cuts off USB, so with USB plugged in the board goes to sleeping but doesn't sleep: the log and uploads keep working, but to see it really sleep, unplug it. The e-paper panel is put to sleep separately (`hibernate()`) after each draw.

## Charging

`power_is_charging` (`src/base/power.cpp`) goes by the voltage on `CHRG_STATUS_PIN` (GPIO 10), not `digitalRead`, which is HIGH whether it charges or not: per the [V3 schematic](https://github.com/sqfmi/watchy-hardware/blob/v3.0/WatchySchematic.pdf) the pin sits between 51k to USB's 5 V and 100k to the charger's STAT pin (TP4054; low while charging). The pin's internal pull-down brings both levels into the ADC's range (its ceiling is 3059 mV); it's set after the first `analogRead`, which clears the pulls. Charging measured 1250 to 1300 mV; full is calculated as about 1530 mV, not measured yet. `POWER_CHARGING_MAX_MV` is the threshold; with USB in, the status line and each change log the voltage. The pull-down isn't a plain resistor (17k at 0.5 V, 31k at 2.5 V), and enabling the RTC's pull-down too changes nothing.

## Code style: modules with opaque types

Same conventions as the user's Pebble C projects (`pebble` skill, `c-modules.md`), adapted to Arduino. Write C-style code in C++ files (the Watchy library is C++, so modules are `.cpp`).

```
furball-watchy.ino          #include "src/base/base.h"; setup() → base_init(), loop() → base_loop(base); nothing else
src/app.cpp/.h              what the watch does: the toy, or the messages after the back button (back again: the toy; APP_SHOW_MESSAGES 0 turns that off); after 1 min of sleeping, the toy on a cleared screen; owns both, the charging label and the power label
src/messages.h              the messages: the toy picks one at random (never the same twice in a row), the messages screen goes through them; only messages/messages.cpp includes it
src/base/base.cpp/.h        the foundation: starts Serial and the display, owns the buttons, the accelerometer, the vibration, the power and the app
src/base/display.cpp/.h     DisplayRef, the type of the library's display; display_refresh_fast, a partial refresh with a shorter waveform
src/base/util.h             LOG_INFO/LOG_ERROR, guards, MIN/MAX/CLAMP
src/base/log.cpp/.h         where LOG_* go: Serial, and a buffer that a reset keeps, printed by log_dump; stateless functions
src/base/buttons.cpp/.h     the four buttons (menu, back, up, down); the base logs their presses and releases
src/base/button.cpp/.h      one debounced push button; owned by the buttons
src/base/accelerometer.cpp/.h  the BMA423 on I2C: reading, direction, steps, wrist tilt; single and double taps found in its samples; the base logs only direction changes
src/base/vibration.cpp/.h   the vibration motor: buzzes and patterns (ms on, off, on, ...) without blocking
src/base/power.cpp/.h       when the board light-sleeps: awake until idle, then sleeping until a button or the accelerometer; USB and charging
src/cat/cat.cpp/.h          plays the zoom into the cat's mouth, ending all black inside it; calls did_end after; owned by the toy
src/charging_label/charging_label.cpp/.h  "Bzz…" in the middle of the blank white screen while USB charges the battery, not over the cat or a message; owned by the app
src/font/font.cpp/.h        text in the 10x21 px font (generated/font_10x21.h), dithered into the display's buffer; stateless functions, no init
src/message/message.cpp/.h  white text on a black screen in the font (font.h), wrapped, left-aligned in a centred block; owned by the toy and by the messages, one each
src/messages/messages.cpp/.h  one message at a time (message.h), up and down for the previous and the next; messages_get_random and messages_get_text for the others; owned by the app
src/power_label/power_label.cpp/.h  for debugging: ON at the top right while the power is awake, OFF once it's sleeping, drawn over the other modules' screens; owned by the app, off unless APP_SHOW_POWER_LABEL is 1
src/sleeping/sleeping.cpp/.h  the circle at the top left while the board sleeps, drawn over the other modules' screens; owned by the toy
src/toy/toy.cpp/.h          face down, then face up plays the cat, vibrates and shows a message, then sleeps; toy_stop when the messages take over; owns the cat, the message, the sleeping; gets the messages from the app; owned by the app
src/generated/              made by tools: bitmaps by tools/image.py (each header starts with the command that made it, to run again after a
                            change), the font by tools/font/font.py (see Font)
src/<folder>/<name>.cpp/.h  one feature each
```

All code lives in `src/` (Arduino compiles `src/` recursively; other subfolders are ignored). Include siblings as `"name.h"`, and across folders by relative path (`"../cat/cat.h"`, `"../base/util.h"`).

### Header

```cpp
#pragma once

#include <Arduino.h>

typedef struct Ticker *TickerRef;   // opaque: struct is only defined in ticker.cpp

typedef void (*TickerHandler)(uint32_t now, void *context);

// What it wraps, when the handler runs, ownership and limits.
TickerRef ticker_init(uint32_t interval_ms, TickerHandler handler, void *context);
void ticker_deinit(TickerRef ticker);
```

- Handle type is `<Name>Ref`, a pointer to an incomplete `struct <Name>`. Callers never see fields.
- Functions are `<name>_<verb>`: `_init`, `_deinit`, `_get_<x>`, `_set_<x>`.
- Callbacks always carry a `void *context`, passed at init and handed back on every call.
  - One callback: `typedef void (*<Name>Handler)(..., void *context);`
  - Several: a struct of function pointers passed by value; any member may be NULL.
- UI components take one options struct by value, each field commented (units, constraints).
- Document non-obvious behaviour in the header comment: when handlers fire (and don't), what 0/NULL means.
- End the `_init` comment with who owns it, e.g. `// Owned by the app (app.h).` (or who creates it and who it's handed to).
- No classes, no `new`/`delete`, no exceptions, no STL in module APIs.

### Implementation

```cpp
#include "ticker.h"
#include "../base/util.h"

struct Ticker {
  uint32_t interval_ms;
  uint32_t last_ms;
  TickerHandler handler;
  void *context;
};

static void prv_fire(TickerRef ticker) { ... }   // private: prv_ prefix

TickerRef ticker_init(uint32_t interval_ms, TickerHandler handler, void *context) {
  GUARD_OPTIONS(interval_ms > 0, "Ticker interval must be > 0");
  ALLOC_REF(TickerRef, ticker);
  ticker->interval_ms = interval_ms;
  ticker->handler = handler;
  ticker->context = context;
  return ticker;
}

void ticker_deinit(TickerRef ticker) {
  if (!ticker) {
    return;
  }
  free(ticker);
}
```

- Includes: own header first, then `util.h`, then library headers. `<Fonts/...>` go after `<Watchy.h>`: Arduino only finds them once it has pulled in the GFX library.
- Allocate with `ALLOC_REF(<Name>Ref, name)` (util.h): declares `name`, `calloc`s the struct zeroed, and logs and returns NULL if there's no memory. Allocate the struct first, before creating anything it holds. Structs hold only plain data and pointers.
- Validate options at the top of `_init` with `GUARD_OPTIONS(<what valid options look like>, fmt, ...)` (util.h; logs and returns NULL). When something created later in `_init` fails, clean up with the module's own `_deinit` and return NULL: `GUARD_INIT(app->cat, app_deinit, app)` (util.h). The struct is zeroed and every `_deinit` takes NULL, so it frees just what was created so far.
- Every public function is NULL-safe: `_deinit(NULL)` is a no-op, getters return 0/NULL, setters return.
- Setters return early when the value is unchanged; state setters call their change handler only on a real change.
- Call handlers only if non-NULL: `if (x->handler) x->handler(..., x->context);`
- Static functions use `prv_`, file-level statics use `s_`.
- Global hardware/services (display, buttons, accelerometer, RTC) get one owning module. Modules keep no `static s_<name>` instance and don't refuse a second `_init`: its owner (`Base`, `App`, or the module it belongs to) creates it once and holds the only ref; say "create only one" in the header when a second would clash.
- Arduino has no event loop: modules that need time get a `<name>_update(ref)`, which drives their handlers. `base_loop` calls `buttons_update`, `accelerometer_update`, `vibration_update`, `power_update`, `app_update` (state and input, no drawing), `app_draw` and then `power_sleep`; the app passes on to its features' `<name>_update` and `<name>_draw`.
- `<name>_draw` runs on every loop, so it returns early unless something changed (`is_dirty`, set at init and on a change): a full refresh blocks for about 2 s. A press can start and end during a refresh, so `buttons_is_pressed` alone misses quick ones: use the handlers or compare `buttons_get_press_count`.
- The sketch creates `Base`, which creates `App`, which creates the features. `Base` holds the hardware refs, `App` the features' refs; each converts between its modules in its handlers. Deinit in reverse order of init.

### Formatting

Run `./tools/format.sh` after changing code: it runs `clang-format` (from Homebrew) on `furball-watchy.ino` and everything in `src/`.

`.clang-format`: LLVM base, `IndentWidth: 2`, `UseTab: Never`, `PointerAlignment: Right`, `ColumnLimit: 140`, `AllowShortFunctionsOnASingleLine: None`.
