#pragma once

#include <Arduino.h>

typedef struct Power *PowerRef; // opaque: struct is only defined in power.cpp

typedef enum {
  POWER_STATE_AWAKE,    // the loop runs all the time
  POWER_STATE_SLEEPING, // nothing happened for a while: the board light-sleeps between events
} PowerState;

typedef void (*PowerHandler)(PowerState state, void *context);

typedef struct {
  uint32_t idle_ms;        // how long without power_wake before it goes to sleeping; > 0
  PowerHandler did_change; // on every change of state, from power_wake or power_update; may be NULL
  void *context;           // passed to did_change
} PowerOptions;

// When the board sleeps. Awake, the loop runs as usual; after idle_ms without power_wake it goes to sleeping, and
// power_sleep then light-sleeps the board until a button is pressed, the accelerometer raises its interrupt pin
// (ACC_INT_1_PIN, high), USB is plugged in, or the timer (power_set_timer) is due. RAM, millis and the sensors keep going; the code
// continues after power_sleep. Starts awake. Create only one. Returns NULL for an idle_ms of 0 or if allocation fails.
// Owned by the base (base.h).
PowerRef power_init(PowerOptions options);

// Something happened that the user did: back to awake (did_change runs if it was sleeping), and idle_ms starts over.
// No-op for NULL.
void power_wake(PowerRef power);

// Goes to sleeping now, as if idle_ms had passed (did_change runs if it was awake); power_wake ends it as usual. No-op
// for NULL.
void power_rest(PowerRef power);

// Call on every loop, before the app draws: goes to sleeping once idle_ms has passed, so the app can draw that before
// power_sleep. Logs USB being plugged in and out, and charging starting and ending. No-op for NULL.
void power_update(PowerRef power);

// Call at the end of the loop, when nothing needs the CPU: light-sleeps if sleeping and USB isn't plugged in (light
// sleep drops USB, which would end the serial log and uploads), and returns after the wake. Otherwise waits a few ms.
// Returns at once if a wake pin is already active, such as a button still held. No-op for NULL.
void power_sleep(PowerRef power);

// Wakes the board from power_sleep ms from now, for something due then while nothing else may happen; 0 for no timer. Holds
// for every power_sleep until set again: once it's due, power_sleep doesn't light-sleep, so set it to 0 (or later) when done.
// No-op for NULL.
void power_set_timer(PowerRef power, uint32_t ms);

// POWER_STATE_AWAKE for NULL.
PowerState power_get_state(PowerRef power);

// How long it has been sleeping, in ms, without a power_wake in between; the board's wakes to read the accelerometer don't end
// it. 0 when awake, and for NULL.
uint32_t power_get_sleeping_ms(PowerRef power);

// From USB_DET_PIN, read now. false for NULL.
bool power_is_usb_connected(PowerRef power);

// Whether USB charges the battery, as of the last power_update: true from about 1 s after USB is plugged in until the battery is full,
// false at once when it's unplugged. false for NULL.
bool power_is_charging(PowerRef power);

// For logs: the voltage on the charger's status pin, read now, in mV, which power_is_charging goes by (power.cpp): lower while it
// charges. Means nothing without USB. 0 for NULL.
uint32_t power_get_charger_mv(PowerRef power);

// The battery's voltage, read now, in mV: about 4200 full, 3300 empty; reads the charger's voltage while USB is plugged in.
// 0 for NULL.
uint32_t power_get_battery_mv(PowerRef power);

// For logs: how many times power_sleep light-slept since init, and what woke it, by the wake pins active right after, e.g.
// "120 sleeps, woken by accelerometer 110, back button 2, timer 8, other 0". "" for NULL.
void power_format_wakes(PowerRef power, char *text, size_t size);

// For logs, e.g. "sleeping". NULL for a value that isn't a PowerState.
const char *power_get_state_name(PowerState state);

void power_deinit(PowerRef power);
