# furball-watchy

A sketch for the [Watchy V3](https://watchy.sqfmi.com) (ESP32-S3, 1.54" 200x200 e-paper). Turn the watch face down, then face up: it zooms into a cat's mouth, vibrates, and shows a message:

> After each hairball, you'll want to eat again.

![The zoom](tools/assets/bill_the_cat_ack_zoom.gif)

Turning it face down again stops whatever is playing, and the next face up starts over. In between, the board light-sleeps; a small circle at the top left of the screen shows when it's asleep.

## Requirements

- Arduino IDE 2 (its bundled `arduino-cli` is used by the scripts)
- The `esp32` board package (Espressif), board **ESP32S3 Dev Module** (`esp32:esp32:esp32s3`)
- The **Watchy** library, which brings in GxEPD2 and Adafruit GFX
- Optional: `clang-format` (Homebrew) for `tools/format.sh`, and [`uv`](https://docs.astral.sh/uv/) for `tools/image.py`

Board options and the serial port are in [.vscode/arduino.yaml](.vscode/arduino.yaml); change `port` to the one your watch shows up on. Keep `USBMode=hwcdc` and `CDCOnBoot=cdc`: the serial log goes over USB.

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

While USB is plugged in, the board never actually sleeps (light sleep would cut off USB); unplug it to see it sleep.

## Layout

```
furball-watchy.ino  setup() and loop(): start the base and run it
src/app.*           what the watch does: face down, face up, cat, vibration, message
src/base/           the hardware: display, buttons, accelerometer (BMA423), vibration motor, sleep
src/cat/            the zoom into the cat's mouth
src/message/        white text on black, wrapped and centred
src/sleeping/       the circle shown while the board sleeps
src/generated/      bitmaps made by tools/image.py
tools/              upload, format and image scripts, and the source image
```

The code is C-style C++: modules with opaque `<Name>Ref` types, `_init` / `_deinit` / `_update` / `_draw` functions, and no classes. [CLAUDE.md](CLAUDE.md) has the conventions and the hardware notes (display refreshes, the accelerometer, sleep).

## Images

`tools/image.py` turns an image into 1-bit bitmaps for the panel, or into a zoom animation. Each generated header starts with the command that made it; run it again after changing the image or the options:

```bash
uv run tools/image.py tools/assets/BillTheCatAck.jpg src/generated/bill_the_cat_ack_zoom.h --fill --zoom 324,352,50 \
  --frames 17 --ease in-out --start 188 --extra 1 --preview tools/assets/bill_the_cat_ack_zoom.gif
```

See the top of [tools/image.py](tools/image.py) for all its options.

## Formatting

```bash
./tools/format.sh
```
