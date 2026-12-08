#include "log.h"
#include "util.h"
#include <esp_attr.h>
#include <stdarg.h>

#define LOG_BUFFER_SIZE 16384
#define LOG_LINE_SIZE 192    // longer lines are cut
#define LOG_MAGIC 0x4C4F4731 // "LOG1": the buffer holds a log, not what RAM held at power-on

typedef struct {
  uint32_t magic;
  uint32_t head;   // where the next byte goes
  uint32_t length; // bytes held, up to LOG_BUFFER_SIZE
  char text[LOG_BUFFER_SIZE];
} LogBuffer;

// Not cleared at boot (noinit): a reset keeps it. Checked by log_begin.
static __NOINIT_ATTR LogBuffer s_log;

static void prv_append(const char *text, size_t length) {
  for (size_t i = 0; i < length; i++) {
    s_log.text[s_log.head] = text[i];
    s_log.head = (s_log.head + 1) % LOG_BUFFER_SIZE;
  }
  s_log.length = MIN(s_log.length + length, (uint32_t)LOG_BUFFER_SIZE);
}

void log_write(char level, const char *fmt, ...) {
  char line[LOG_LINE_SIZE];
  int prefix = snprintf(line, sizeof(line), "[%c] ", level);
  va_list args;
  va_start(args, fmt);
  vsnprintf(line + prefix, sizeof(line) - prefix, fmt, args);
  va_end(args);
  Serial.printf("%s\n", line);

  if (s_log.magic != LOG_MAGIC) {
    return; // before log_begin
  }
  uint32_t ms = millis();
  char stamp[24];
  int stamp_length = snprintf(stamp, sizeof(stamp), "%lu.%03lu ", (unsigned long)(ms / 1000), (unsigned long)(ms % 1000));
  prv_append(stamp, stamp_length);
  prv_append(line, strlen(line));
  prv_append("\n", 1);
}

void log_begin(int reset_reason) {
  if (s_log.magic != LOG_MAGIC || s_log.head >= LOG_BUFFER_SIZE || s_log.length > LOG_BUFFER_SIZE) {
    s_log.magic = LOG_MAGIC;
    s_log.head = 0;
    s_log.length = 0;
  }
  char line[64];
  int length = snprintf(line, sizeof(line), "--- boot, reset reason %d ---\n", reset_reason);
  prv_append(line, length);
}

void log_dump(void) {
  if (s_log.magic != LOG_MAGIC) {
    return;
  }
  Serial.printf("--- log, %lu bytes ---\n", (unsigned long)s_log.length);
  uint32_t start = (s_log.head + LOG_BUFFER_SIZE - s_log.length) % LOG_BUFFER_SIZE;
  char chunk[256];
  uint32_t done = 0;
  while (done < s_log.length) {
    uint32_t count = MIN(s_log.length - done, (uint32_t)sizeof(chunk));
    for (uint32_t i = 0; i < count; i++) {
      chunk[i] = s_log.text[(start + done + i) % LOG_BUFFER_SIZE];
    }
    Serial.write((const uint8_t *)chunk, count);
    done += count;
  }
  Serial.printf("--- end of log ---\n");
}
