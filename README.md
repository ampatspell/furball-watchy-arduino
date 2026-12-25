# furball-watchy

A sketch for the [Watchy V3](https://watchy.sqfmi.com) (ESP32-S3, 1.54" 200x200 e-paper). Turn the watch face down, then face up: it zooms into a cat's mouth, vibrates, and shows a message picked at random from [src/messages.h](src/messages.h) (never the same one twice in a row), such as:

> Apetīte rodas pēc spalvu kamola izvemšanas.

![The watch: face down, face up, the zoom and a message](src/assets/IMG_5221.gif)

Turning it face down again stops whatever is playing, and the next face up starts over. In between, the board light-sleeps (see [Sleep and battery](#sleep-and-battery)), and after a minute of sleep the screen is cleared white. To have a small circle at the top left of the screen show when it's asleep, set `TOY_SHOW_SLEEPING` to 1 in [src/toy/toy.cpp](src/toy/toy.cpp).

The back button switches to the messages screen: all the messages, one at a time, with up and down for the previous and the next. Back again returns to the cat. Set `APP_SHOW_MESSAGES` to 0 in [src/app.cpp](src/app.cpp) to turn the screen off; back then does nothing.

To add a message, add it to [src/messages.h](src/messages.h). Only characters in the font show (see [Font](#font)); others are drawn as `?`, and `\n` breaks a line.

## Requirements

- Arduino IDE 2 (its bundled `arduino-cli` is used by the scripts)
- The `esp32` board package (Espressif), board **ESP32S3 Dev Module** (`esp32:esp32:esp32s3`)
- The **Watchy** library, which brings in GxEPD2 and Adafruit GFX
- Optional: `clang-format` (Homebrew) for `tools/format.sh`, `cloc` (Homebrew) for `tools/cloc.sh`, and [`uv`](https://docs.astral.sh/uv/) for `tools/image.py` and `tools/font/font.py`

Board options and the serial port are in [.vscode/arduino.yaml](.vscode/arduino.yaml); change `port` to the one your watch shows up on. Keep `USBMode=hwcdc` and `CDCOnBoot=cdc`: the serial log goes over USB. `CPUFreq=80` saves battery (see [Sleep and battery](#sleep-and-battery)).

## Build and upload

```bash
./tools/upload.sh
```

Builds, uploads, and then shows the serial log at 115200 baud (also the VS Code task **Upload and monitor**). Stop the VS Code Serial Monitor first if it's open, or the upload fails with "port is busy".

To only build:

```bash
"/Applications/Arduino IDE.app/Contents/Resources/app/lib/backend/resources/arduino-cli" compile \
  --fqbn "esp32:esp32:esp32s3:$(sed -n 's/^configuration: //p' .vscode/arduino.yaml)" \
  --build-path build .
```

## Sleep and battery

After 2 s with no button press and no turn, the board goes to sleep. It light-sleeps, not deep-sleeps, so everything in RAM survives, and it wakes on:

- a button,
- the watch moving (the accelerometer's any-motion feature; a bump that doesn't turn the watch over puts it straight back to sleep),
- USB being plugged in,
- once, a timer for the screen clear a minute into the sleep.

After the clear, nothing wakes a watch lying still. While it sleeps, the accelerometer runs in low power: 50 Hz instead of 200 Hz, duty-cycled, with no taps. A turn has to last a moment before it counts, so a bump doesn't wake the watch.

Being awake costs less too. The CPU runs at 80 MHz instead of the board's default 240, which draws less current (`CPUFreq=80` in [.vscode/arduino.yaml](.vscode/arduino.yaml); 160 is the middle ground if something gets too slow). I2C to the accelerometer runs at 400 kHz instead of 100, so its reads take a quarter of the time (`I2C_HZ` in [src/base/base.cpp](src/base/base.cpp); back to 100000 if the status line shows bus errors).

While USB is plugged in, the board never actually sleeps (light sleep would cut off USB); unplug it to see it sleep. To see on the screen when it does, set `APP_SHOW_POWER_LABEL` to 1 in [src/app.cpp](src/app.cpp): `ON` at the top right while it's awake, `OFF` while it sleeps.

While USB charges the battery, `Bzz…` shows in the middle of the blank white screen (after the clear, or after a restart), not over the cat or a message; it goes away once the battery is full or USB is unplugged.

The serial log has a status line every minute while awake (sleeping, at the next wake): battery voltage, how many times the board slept and what woke it. The log also goes into a buffer that a reset doesn't clear; type `l` in the monitor to print it, e.g. to see what happened while it was unplugged.

## Layout

```
furball-watchy.ino  setup() and loop(): start the base and run it
src/app.*           what the watch does: the toy, or the messages after the back button
src/messages.h      the messages' text
src/base/           the hardware: display, buttons, accelerometer (BMA423), vibration motor, sleep
src/toy/            face down, face up: the cat, the vibration, a random message, then sleep
src/cat/            the zoom into the cat's mouth
src/messages/       the messages screen, and the random pick for the toy
src/message/        white text on black, wrapped, in a centred block
src/font/           text in the 10x21 px font, dithered onto the panel
src/sleeping/       the circle shown while the board sleeps
src/charging_label/ "Bzz…" in the middle of the blank screen while USB charges the battery
src/power_label/    ON / OFF at the top right, for debugging sleep (off by default)
src/generated/      bitmaps made by tools/image.py, and the font made by tools/font/font.py
tools/              upload, format, image and font scripts, and the source image
```

The code is C-style C++: modules with opaque `<Name>Ref` types, `_init` / `_deinit` / `_update` / `_draw` functions, and no classes. [CLAUDE.md](CLAUDE.md) has the conventions and the hardware notes (display refreshes, the accelerometer, sleep).

## Images

`tools/image.py` turns an image into 1-bit bitmaps for the panel, or into a zoom animation. Each generated header starts with the command that made it; run it again after changing the image or the options:

```bash
uv run tools/image.py tools/assets/BillTheCatAck.jpg src/generated/bill_the_cat_ack_zoom.h --fill --zoom 324,352,50 \
  --frames 17 --ease in-out --start 188 --extra 1 --preview tools/assets/bill_the_cat_ack_zoom.gif
```

See the top of [tools/image.py](tools/image.py) for all its options.

## Font

Text is drawn in Ubuntu Mono Regular at 20 px (10x21 px cells), antialiased and dithered for the black and white panel. `tools/font/font.py` renders the characters listed in [tools/font/glyphs.txt](tools/font/glyphs.txt) to `src/generated/font_10x21.h` (and a preview, `tools/font/font-10x21.png`). To add a character, add it to `glyphs.txt` and run:

```bash
./tools/font/font.py
```

It needs `uv` and Ubuntu Mono in `~/Library/Fonts`; `❤` comes from macOS's Menlo instead.

## Formatting

```bash
./tools/format.sh
```

## Line count

```bash
./tools/cloc.sh
```

Counts the sketch, `src/` and `tools/` with [`cloc`](https://github.com/AlDanial/cloc) (Homebrew), without `src/generated/`. Extra arguments go to `cloc`, e.g. `--by-file`.
