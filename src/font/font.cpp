#include "font.h"
#include "../base/util.h"
#include "../generated/font_10x21.h"

#define FONT_SOLID 130 // coverage (0-255) from which a pixel of a glyph is coloured: the panel has no greys
#define FONT_FAINT 24  // coverage below which it's left alone; between the two it's dithered, so the edges thicken the strokes
#define FONT_GLYPH_SIZE (FONT_10X21_WIDTH * FONT_10X21_HEIGHT)
#define FONT_DRAW_MAX_LINES 16 // font_draw's lines, on the stack

static_assert(FONT_WIDTH == FONT_10X21_WIDTH && FONT_HEIGHT == FONT_10X21_HEIGHT && FONT_BASELINE == FONT_10X21_BASELINE,
              "font.h's metrics have to match the generated font");

// A 4x4 Bayer matrix: the order in which the pixels of a 4x4 block get coloured as the coverage rises.
static const uint8_t s_bayer[4][4] = {
    {0, 8, 2, 10},
    {12, 4, 14, 6},
    {3, 11, 1, 9},
    {15, 7, 13, 5},
};

// The length in bytes of the UTF-8 character at the start of text; 0 at the end of the text.
static size_t prv_get_character_length(const char *text) {
  if (!text[0]) {
    return 0;
  }
  size_t length = 1;
  while ((text[length] & 0xC0) == 0x80) { // the bytes after the first are 10xxxxxx
    length++;
  }
  return length;
}

// The pixels of a character's glyph in font_10x21_data; NULL if the font doesn't have it.
static const uint8_t *prv_find_glyph(const char *character, size_t length) {
  const char *candidate = FONT_10X21_CHARACTERS;
  for (int i = 0; i < FONT_10X21_COUNT; i++) {
    size_t candidate_length = prv_get_character_length(candidate);
    if (candidate_length == length && memcmp(candidate, character, length) == 0) {
      return &font_10x21_data[i * FONT_GLYPH_SIZE];
    }
    candidate += candidate_length;
  }
  return NULL;
}

// Whether a pixel at x, y on the screen with this coverage is coloured. By screen position, so the pattern lines up across glyphs.
static bool prv_is_set(uint8_t coverage, int16_t x, int16_t y) {
  if (coverage >= FONT_SOLID) {
    return true;
  }
  if (coverage < FONT_FAINT) {
    return false;
  }
  uint8_t level = (coverage - FONT_FAINT) * 16 / (FONT_SOLID - FONT_FAINT); // 0-15
  return level >= s_bayer[y & 3][x & 3];
}

static void prv_draw_glyph(DisplayRef display, const uint8_t *glyph, int16_t x, int16_t y, uint16_t color) {
  for (int16_t row = 0; row < FONT_10X21_HEIGHT; row++) {
    for (int16_t column = 0; column < FONT_10X21_WIDTH; column++) {
      if (prv_is_set(glyph[row * FONT_10X21_WIDTH + column], x + column, y + row)) {
        display->drawPixel(x + column, y + row, color);
      }
    }
  }
}

// Draws the characters in text up to end (or its '\0'), from x, y.
static void prv_draw_characters(DisplayRef display, const char *text, const char *end, int16_t x, int16_t y, uint16_t color) {
  size_t length;
  while (text < end && (length = prv_get_character_length(text)) > 0) {
    if (text[0] != ' ') {
      const uint8_t *glyph = prv_find_glyph(text, length);
      if (!glyph) {
        glyph = prv_find_glyph("?", 1);
      }
      prv_draw_glyph(display, glyph, x, y, color);
    }
    x += FONT_10X21_WIDTH;
    text += length;
  }
}

// Where something space px narrower than what it's aligned in starts, from where that starts.
static int16_t prv_align(int16_t space, FontAlign align) {
  switch (align) {
  case FONT_ALIGN_CENTER:
    return space / 2;
  case FONT_ALIGN_RIGHT:
    return space;
  default:
    return 0;
  }
}

static int16_t prv_align_vertical(int16_t space, FontVerticalAlign align) {
  switch (align) {
  case FONT_VERTICAL_ALIGN_CENTER:
    return space / 2;
  case FONT_VERTICAL_ALIGN_BOTTOM:
    return space;
  default:
    return 0;
  }
}

void font_draw_text(DisplayRef display, const char *text, int16_t x, int16_t y, uint16_t color) {
  if (!display || !text) {
    return;
  }
  prv_draw_characters(display, text, text + strlen(text), x, y, color);
}

int16_t font_get_text_width(const char *text) {
  if (!text) {
    return 0;
  }
  int16_t width = 0;
  size_t length;
  while ((length = prv_get_character_length(text)) > 0) {
    width += FONT_10X21_WIDTH;
    text += length;
  }
  return width;
}

// How many characters (not bytes) there are from start to end.
static uint16_t prv_count_characters(const char *start, const char *end) {
  uint16_t count = 0;
  while (start < end) {
    start += prv_get_character_length(start);
    count++;
  }
  return count;
}

// If the last of lines is a single word, moves the word before it down from the line above, so it isn't left on its own: only if that
// line is in the same paragraph (no '\n' between them), keeps at least two words, and the two words fit in a line.
static void prv_avoid_orphan(FontLine *lines, uint8_t count, uint16_t max_characters) {
  if (count < 2) {
    return;
  }
  FontLine *last = &lines[count - 1];
  FontLine *previous = &lines[count - 2];
  if (last->length == 0 || memchr(last->start, ' ', last->length)) {
    return;
  }
  const char *previous_end = previous->start + previous->length;
  for (const char *c = previous_end; c < last->start; c++) {
    if (*c != ' ') {
      return; // a '\n': another paragraph
    }
  }
  const char *word = previous_end; // the start of the previous line's last word
  while (word > previous->start && word[-1] != ' ') {
    word--;
  }
  const char *kept_end = word; // of what stays on the previous line
  while (kept_end > previous->start && kept_end[-1] == ' ') {
    kept_end--;
  }
  const char *kept_start = previous->start;
  while (kept_start < kept_end && *kept_start == ' ') {
    kept_start++;
  }
  if (!memchr(kept_start, ' ', kept_end - kept_start)) {
    return; // the previous line would be left with one word, or none
  }
  const char *last_end = last->start + last->length;
  uint16_t characters = prv_count_characters(word, last_end);
  if (characters > max_characters) {
    return;
  }
  previous->length = kept_end - previous->start;
  previous->width = prv_count_characters(previous->start, kept_end) * FONT_10X21_WIDTH;
  last->start = word;
  last->length = last_end - word;
  last->width = characters * FONT_10X21_WIDTH;
}

uint8_t font_wrap_text(const char *text, int16_t width, FontLine *lines, uint8_t max_lines) {
  if (!text || !lines || max_lines == 0) {
    return 0;
  }
  uint16_t max_characters = MAX(width / FONT_10X21_WIDTH, 1);
  uint8_t count = 0;
  const char *p = text;
  while (count < max_lines) {
    const char *start = p;
    const char *end = p;     // of the line so far
    uint16_t characters = 0; // from start to end
    uint16_t gap = 0;        // spaces from end to p
    while (*p && *p != '\n') {
      const char *word_end = p;
      uint16_t word_characters = 0;
      while (*word_end && *word_end != ' ' && *word_end != '\n') {
        word_end += prv_get_character_length(word_end);
        word_characters++;
      }
      if (characters + gap + word_characters > max_characters) {
        if (end > start) {
          break; // the word starts the next line
        }
        // Wider than a line on its own: as much of it as fits, without the spaces before it; the rest starts the next line.
        start = p;
        end = p;
        characters = 0;
        while (characters < max_characters && end < word_end) {
          end += prv_get_character_length(end);
          characters++;
        }
        p = end;
        break;
      }
      characters += gap + word_characters;
      end = word_end;
      p = word_end;
      gap = 0;
      while (*p == ' ') {
        p++;
        gap++;
      }
    }
    lines[count].start = start;
    lines[count].length = end - start;
    lines[count].width = characters * FONT_10X21_WIDTH;
    count++;
    if (*p == '\n') {
      p++;
    } else if (!*p) {
      prv_avoid_orphan(lines, count, max_characters); // only when the text ends on the last line
      break;
    }
  }
  return count;
}

int16_t font_get_lines_width(const FontLine *lines, uint8_t count) {
  if (!lines) {
    return 0;
  }
  int16_t width = 0;
  for (uint8_t i = 0; i < count; i++) {
    width = MAX(width, lines[i].width);
  }
  return width;
}

void font_draw_lines(DisplayRef display, const FontLine *lines, uint8_t count, int16_t x, int16_t y, int16_t width, FontAlign align,
                     uint16_t color) {
  if (!display || !lines) {
    return;
  }
  for (uint8_t i = 0; i < count; i++) {
    const FontLine *line = &lines[i];
    int16_t line_x = x + prv_align(width - line->width, align);
    prv_draw_characters(display, line->start, line->start + line->length, line_x, y + i * FONT_HEIGHT, color);
  }
}

uint8_t font_draw(DisplayRef display, FontDrawOptions options) {
  if (!display || !options.text) {
    return 0;
  }
  FontLine lines[FONT_DRAW_MAX_LINES];
  uint8_t max_lines = MIN(MAX(options.height, 0) / FONT_HEIGHT, FONT_DRAW_MAX_LINES);
  uint8_t count = font_wrap_text(options.text, options.width, lines, max_lines);
  int16_t block_width = font_get_lines_width(lines, count);
  int16_t x = options.x + prv_align(options.width - block_width, options.block_align);
  int16_t y = options.y + prv_align_vertical(options.height - count * FONT_HEIGHT, options.block_vertical_align);
  font_draw_lines(display, lines, count, x, y, block_width, options.align, options.color);
  return count;
}
