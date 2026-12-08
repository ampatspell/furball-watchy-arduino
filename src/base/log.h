#pragma once

#include <Arduino.h>

// The log: LOG_INFO and LOG_ERROR (util.h) come here. Each line goes to Serial (USB) and, stamped with the seconds since
// boot, into a buffer in RAM that a reset (the reset button, an upload, a crash, a brownout) doesn't clear, so lines
// written without USB, while the board light-sleeps, can be read later: log_dump prints them. The buffer keeps the
// newest 16 KB, across resets; only a power loss clears it. Stateless functions, no init; one buffer for the board.

// A line, without the newline; level is 'I' or 'E'.
void log_write(char level, const char *fmt, ...) __attribute__((format(printf, 2, 3)));

// Call once at boot, first: checks the buffer that the last run left and marks where this run starts in it.
void log_begin(int reset_reason);

// Prints the buffer to Serial, oldest line first, between two marker lines.
void log_dump(void);
