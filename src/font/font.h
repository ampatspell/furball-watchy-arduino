#pragma once

#include "../base/display.h"

// Text in timetable's 10x21 px monospace font (generated/font_10x21.h), drawn pixel by pixel into the display's buffer. The font is
// smooth, the panel isn't: a pixel is coloured where the glyph covers it well, left alone where it barely does, and dithered between.
// Every character is a cell 10 px wide, spaces included; characters the font doesn't have are drawn as "?". Stateless: no init.

#define FONT_WIDTH 10    // px, every character's cell
#define FONT_HEIGHT 21   // px, from the top of a cell to its bottom
#define FONT_BASELINE 17 // px from the top of a cell

// Draws text (UTF-8) in color with the top left of its first cell at x, y. Only the glyphs' pixels are drawn: the background is left
// as it is. Into the buffer only: no refresh. No-op for NULL display or text.
void font_draw_text(DisplayRef display, const char *text, int16_t x, int16_t y, uint16_t color);

// The width of text in px: FONT_WIDTH for every character (not byte). 0 for NULL.
int16_t font_get_text_width(const char *text);

typedef enum {
  FONT_ALIGN_LEFT,
  FONT_ALIGN_CENTER,
  FONT_ALIGN_RIGHT,
} FontAlign;

typedef enum {
  FONT_VERTICAL_ALIGN_TOP,
  FONT_VERTICAL_ALIGN_CENTER,
  FONT_VERTICAL_ALIGN_BOTTOM,
} FontVerticalAlign;

// One line of wrapped text: a piece of it, not a copy.
typedef struct {
  const char *start; // into the text
  uint16_t length;   // bytes, not characters
  int16_t width;     // px
} FontLine;

// Splits text (UTF-8) into lines at most width px wide (at least one character), at spaces and at '\n'. The spaces a line breaks at are
// left out of both lines; a word wider than a line is broken where the line is full. If the text's last line would be a single word,
// the word before it moves down to it, unless that would leave the line above with one word or the two don't fit, or a '\n' is between
// them. Fills at most max_lines and returns how many: at least 1 (an empty line for ""), the rest of the text is left out. The lines point
// into text, so it has to outlive them. 0 for NULL text or lines, or no max_lines.
uint8_t font_wrap_text(const char *text, int16_t width, FontLine *lines, uint8_t max_lines);

// The width of the widest of lines in px: of the block they make. 0 for NULL lines or no count.
int16_t font_get_lines_width(const FontLine *lines, uint8_t count);

// Draws lines from font_wrap_text in color, FONT_HEIGHT px apart, the first with its top at y, each aligned in the width px from x.
// Like font_draw_text: the background is left as it is, into the buffer only. No-op for NULL display or lines.
void font_draw_lines(DisplayRef display, const FontLine *lines, uint8_t count, int16_t x, int16_t y, int16_t width, FontAlign align,
                     uint16_t color);

typedef struct {
  const char *text;                       // UTF-8; wrapped as by font_wrap_text
  int16_t x, y;                           // px, the top left of the box
  int16_t width, height;                  // px, the box: the lines are at most width wide, and as many as fit in height
  FontAlign align;                        // each line in the block of lines, which is as wide as the widest
  FontAlign block_align;                  // the block across the box
  FontVerticalAlign block_vertical_align; // the block from top to bottom of the box
  uint16_t color;
} FontDrawOptions;

// Wraps text to the box and draws the lines that fit in it (at most 16), aligned as the options say. The rest of the text is left out;
// nothing if the box is less than FONT_HEIGHT tall. Like font_draw_text: the background is left as it is, into the buffer only. Returns
// how many lines it drew. 0 and no-op for NULL display or text.
uint8_t font_draw(DisplayRef display, FontDrawOptions options);
