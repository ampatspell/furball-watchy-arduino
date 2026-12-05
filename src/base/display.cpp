#include "display.h"
#include "util.h"

// The fast refresh's drive: frames of the waveform's first phase (black and white pixels pushed to their new colour). Fewer is faster
// but leaves more of the previous picture; the panel's own waveform is about 450 ms.
#define DISPLAY_FAST_DRIVE_FRAMES 0x04

// The SSD1681's waveform (LUT, command 0x32: 153 bytes) and the voltages after it (EOPT 0x3F, gate 0x03, source 0x04, VCOM 0x2C), from
// Waveshare's partial refresh for the same panel (epd1in54_V2). Built in prv_load_lut: only a few bytes aren't 0.
#define DISPLAY_LUT_BYTES 153

// The library's commands and its waiting for the panel are protected: a class derived from it may take pointers to them.
struct DisplayAccess : WatchyDisplay {
  static void command(WatchyDisplay &epd, uint8_t command) {
    (epd.*(&DisplayAccess::_writeCommand))(command);
  }
  static void data(WatchyDisplay &epd, uint8_t data) {
    (epd.*static_cast<void (GxEPD2_EPD::*)(uint8_t)>(&DisplayAccess::_writeData))(data);
  }
  static void wait(WatchyDisplay &epd, const char *comment, uint16_t busy_ms) {
    (epd.*(&DisplayAccess::_waitWhileBusy))(comment, busy_ms);
  }
};

// The buffer the library draws into is private and has no getter. An explicit instantiation may name private members, so this one
// hands out a pointer to it.
typedef GxEPD2_BW<WatchyDisplay, WatchyDisplay::HEIGHT> Display;
struct DisplayBufferTag {
  typedef uint8_t (Display::*Pointer)[(WatchyDisplay::WIDTH / 8) * WatchyDisplay::HEIGHT];
  friend Pointer prv_buffer_pointer(DisplayBufferTag);
};
template <typename Tag, typename Tag::Pointer pointer> struct DisplayBufferAccess {
  friend typename Tag::Pointer prv_buffer_pointer(Tag) {
    return pointer;
  }
};
template struct DisplayBufferAccess<DisplayBufferTag, &Display::_buffer>;

static void prv_command(WatchyDisplay &epd, uint8_t command, const uint8_t *data, size_t length) {
  DisplayAccess::command(epd, command);
  for (size_t i = 0; i < length; i++) {
    DisplayAccess::data(epd, data[i]);
  }
}

static void prv_load_lut(WatchyDisplay &epd) {
  uint8_t lut[DISPLAY_LUT_BYTES] = {0};
  // Voltages per pixel transition (5 rows of 12 groups x 4 phases, 2 bits each): in group 0, phase A drives white to black and black to
  // white; in group 1 it settles both.
  lut[0 * 12 + 0] = 0x00;
  lut[0 * 12 + 1] = 0x40;
  lut[1 * 12 + 0] = 0x80;
  lut[1 * 12 + 1] = 0x80;
  lut[2 * 12 + 0] = 0x40;
  lut[2 * 12 + 1] = 0x40;
  lut[3 * 12 + 1] = 0x80;
  // Timing (12 groups of 7: frames of phases A, B, C, D, repeats).
  lut[60 + 0 * 7 + 0] = DISPLAY_FAST_DRIVE_FRAMES;
  lut[60 + 1 * 7 + 0] = 0x01;
  lut[60 + 1 * 7 + 1] = 0x01;
  // Frame rate of each pair of groups, then gate scan selection.
  for (int i = 0; i < 6; i++) {
    lut[144 + i] = 0x22;
  }
  static const uint8_t eopt = 0x02;
  static const uint8_t gate = 0x17;
  static const uint8_t source[] = {0x41, 0xB0, 0x32};
  static const uint8_t vcom = 0x28;
  prv_command(epd, 0x32, lut, sizeof(lut));
  prv_command(epd, 0x3F, &eopt, 1);
  prv_command(epd, 0x03, &gate, 1);
  prv_command(epd, 0x04, source, sizeof(source));
  prv_command(epd, 0x2C, &vcom, 1);
}

void display_refresh_fast(DisplayRef display) {
  if (!display) {
    return;
  }
  WatchyDisplay &epd = display->epd2;
  uint8_t *buffer = display->*prv_buffer_pointer(DisplayBufferTag());
  epd.writeImage(buffer, 0, 0, WatchyDisplay::WIDTH, WatchyDisplay::HEIGHT); // wakes the panel and powers it on, as display(true) does
  prv_load_lut(epd);                  // the panel forgets it in hibernate, and display(true) loads its own
  static const uint8_t update = 0xCC; // clock and analog on, display mode 2 with the loaded waveform, and stay on
  prv_command(epd, 0x22, &update, 1);
  DisplayAccess::command(epd, 0x20);
  DisplayAccess::wait(epd, "display_refresh_fast", 300);
  epd.writeImageAgain(buffer, 0, 0, WatchyDisplay::WIDTH, WatchyDisplay::HEIGHT); // the previous picture for the next partial refresh
}
