#include "accelerometer.h"
#include "util.h"
#include <Watchy.h> // brings in the library's BMA423 driver (bma423.h) and Wire

#define ACCELEROMETER_INIT_TRIES 3    // reset and look for the sensor this many times before going on without it
#define ACCELEROMETER_POLL_MS 100     // acceleration, direction, steps and tilts
#define ACCELEROMETER_FIFO_POLL_MS 20 // taps: reads the samples the sensor queued since
#define ACCELEROMETER_LSB_PER_G 1024  // 12-bit readings over ±2 g

// A direction is the axis gravity pulls hardest along. A bump, or noise at about 45°, flips it for a read or two, which would wake the
// board for a turn it didn't make.
#define ACCELEROMETER_DIRECTION_MIN_MG 700  // the axis has to read at least this (about 45° from it), or the read keeps the last direction
#define ACCELEROMETER_DIRECTION_HOLD_MS 100 // a new direction counts once it has been read this long, with nothing else read in between

// Taps are found in the sensor's samples, not by the sensor: its tap feature does either single or double taps, and
// in single mode it takes a double tap for a step.
#define ACCELEROMETER_SAMPLE_MS 5       // 200 Hz
#define ACCELEROMETER_TAP_JERK_MG 500   // change between two samples (|dx| + |dy| + |dz|) that counts as a tap
#define ACCELEROMETER_TAP_SHOCK_MS 80   // after a tap, the ringing that isn't another tap
#define ACCELEROMETER_DOUBLE_TAP_MS 400 // the longest gap between the taps of a double tap

#define ACCELEROMETER_FIFO_FRAME 6         // headerless, accelerometer only: x, y, z, 2 bytes each
#define ACCELEROMETER_FIFO_CHUNK_FRAMES 20 // per I2C read: 120 bytes, Wire's buffer is 128
#define ACCELEROMETER_FIFO_FULL_FRAMES 160 // of 170 (1 KB): more means it overflowed and dropped the oldest
#define ACCELEROMETER_FIFO_FLUSH 0xB0      // to BMA4_CMD_ADDR

// The interrupt pin, which wakes a sleeping board, is raised only when the watch moves: the sensor's any-motion feature, which runs at
// 50 Hz whatever the sample rate.
#define ACCELEROMETER_MOTION_THRESHOLD 0xAA // change from the last 50 Hz sample, in 1/2048 g: 83 mg, the driver's default
#define ACCELEROMETER_MOTION_SAMPLES 5      // of 50 Hz, in a row over the threshold: 100 ms, the driver's default

#define ACCELEROMETER_PROBLEM_LOG_MS 1000 // logs bus errors, overflows and a stuck pin at most this often

// I2C reads and writes that failed, since boot. The driver's bus callbacks carry no context, so it's file-level.
static uint32_t s_bus_errors;

struct Accelerometer {
  AccelerometerOptions options;
  struct bma4_dev dev; // the library's C driver state, plain data
  bool has_read;
  uint32_t read_ms;
  uint32_t fifo_read_ms;
  AccelerometerReading reading;
  bool is_low_power; // as set up in the sensor
  AccelerometerDirection direction;
  AccelerometerDirection next_direction; // read since next_direction_ms, not held long enough yet; UNKNOWN for none
  uint32_t next_direction_ms;
  uint32_t steps;
  bool has_sample; // previous sample, to compare the next with; false after a gap
  int16_t sample_x, sample_y, sample_z;
  uint32_t last_spike_ms; // when the latest tap started, in millis
  bool has_spike;
  bool has_pending_tap; // a tap that may yet become the first of a double tap
  uint32_t pending_tap_ms;
  uint32_t tap_count;
  uint32_t double_tap_count;
  uint32_t fifo_overflows;    // reads that found the FIFO full: samples were lost
  uint32_t raised_after_read; // updates that read everything while the pin was raised, and it stayed raised
  uint32_t problem_log_ms;    // last log of the counts above or the bus errors
  uint32_t logged_bus_errors, logged_fifo_overflows, logged_raised_after_read; // as of that log
};

static const char *s_direction_names[] = {
    // in AccelerometerDirection order
    "unknown", "face up", "face down", "top edge", "bottom edge", "left edge", "right edge",
};

// The driver's bus callbacks; they carry no context, so they use Wire directly.
static uint16_t prv_read(uint8_t address, uint8_t reg, uint8_t *data, uint16_t len) {
  Wire.beginTransmission(address);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) {
    s_bus_errors++;
    return BMA4_E_FAIL;
  }
  if (Wire.requestFrom(address, (uint8_t)len) != len) {
    s_bus_errors++;
    return BMA4_E_FAIL;
  }
  for (uint16_t i = 0; i < len; i++) {
    data[i] = Wire.read();
  }
  return BMA4_OK;
}

static uint16_t prv_write(uint8_t address, uint8_t reg, uint8_t *data, uint16_t len) {
  Wire.beginTransmission(address);
  Wire.write(reg);
  Wire.write(data, len);
  if (Wire.endTransmission() != 0) {
    s_bus_errors++;
    return BMA4_E_FAIL;
  }
  return BMA4_OK;
}

static void prv_delay(uint32_t ms) {
  delay(ms);
}

// Normal: 200 Hz for the taps (ACCELEROMETER_SAMPLE_MS: they last a few ms), queued in the FIFO. Low power: 50 Hz, the least the
// sensor's features (steps, tilts, any-motion) run at, averaged over 2 samples, duty-cycled with advanced power save, and nothing queued.
// Writes go while advanced power save is off: with it on, the sensor needs 450 us between writes.
static uint16_t prv_set_power(AccelerometerRef accelerometer, bool is_low_power) {
  struct bma4_dev *dev = &accelerometer->dev;
  uint16_t result = BMA4_OK;
  if (!is_low_power) {
    result |= bma4_set_advance_power_save(BMA4_DISABLE, dev);
    delay(1); // as the driver waits after it, for the sensor's time to sync
  }
  struct bma4_accel_config config = {
      .odr = is_low_power ? BMA4_OUTPUT_DATA_RATE_50HZ : BMA4_OUTPUT_DATA_RATE_200HZ,
      .bandwidth = is_low_power ? BMA4_ACCEL_OSR2_AVG2 : BMA4_ACCEL_NORMAL_AVG4,
      .perf_mode = is_low_power ? BMA4_CIC_AVG_MODE : BMA4_CONTINUOUS_MODE,
      .range = BMA4_ACCEL_RANGE_2G,
  };
  result |= bma4_set_accel_config(&config, dev);
  uint8_t fifo_config_1 = is_low_power ? 0 : BMA4_FIFO_ACCEL; // accelerometer only, no headers, filtered, every sample
  uint8_t flush = ACCELEROMETER_FIFO_FLUSH;
  result |= prv_write(dev->dev_addr, BMA4_FIFO_CONFIG_1_ADDR, &fifo_config_1, 1);
  result |= prv_write(dev->dev_addr, BMA4_CMD_ADDR, &flush, 1);
  accelerometer->has_sample = false; // a gap in the samples
  accelerometer->has_pending_tap = false;
  if (is_low_power) {
    result |= bma4_set_advance_power_save(BMA4_ENABLE, dev);
  }
  accelerometer->is_low_power = is_low_power;
  return result;
}

// Same setup as the library's Watchy::_bmaConfig, but the interrupt pin is raised only on motion: the base polls the rest.
static bool prv_configure(AccelerometerRef accelerometer) {
  struct bma4_dev *dev = &accelerometer->dev;
  dev->dev_addr = BMA4_I2C_ADDR_PRIMARY;
  dev->interface = BMA4_I2C_INTERFACE;
  dev->bus_read = prv_read;
  dev->bus_write = prv_write;
  dev->delay = prv_delay;
  dev->read_write_len = 8;
  dev->resolution = 12;
  dev->feature_len = BMA423_FEATURE_SIZE;

  // Soft reset: the board may have restarted with the sensor already set up. The library's names are swapped:
  // BMA4_RESET_ADDR is the value, BMA4_RESET_SET_MASK the register.
  uint16_t result = BMA4_E_FAIL;
  for (int i = 0; i < ACCELEROMETER_INIT_TRIES && result != BMA4_OK; i++) {
    uint8_t reset = BMA4_RESET_ADDR;
    prv_write(dev->dev_addr, BMA4_RESET_SET_MASK, &reset, 1);
    delay(20);
    result = bma423_init(dev);
    if (result != BMA4_OK) {
      LOG_ERROR("Accelerometer not found (%u), try %d of %d", result, i + 1, ACCELEROMETER_INIT_TRIES);
    }
  }
  if (result != BMA4_OK) {
    return false;
  }
  result = bma423_write_config_file(dev);
  if (result != BMA4_OK) {
    LOG_ERROR("Accelerometer config upload failed (%u)", result);
    return false;
  }

  uint8_t fifo_config_0 = 0x00; // no stop when full: keeps the newest
  result |= prv_write(dev->dev_addr, BMA4_FIFO_CONFIG_0_ADDR, &fifo_config_0, 1);
  result |= prv_set_power(accelerometer, false);
  result |= bma4_set_accel_enable(BMA4_ENABLE, dev); // before the features, which need it

  struct bma423_axes_remap remap = {
      .x_axis = 1,
      .x_axis_sign = 0xFF,
      .y_axis = 0,
      .y_axis_sign = 0xFF,
      .z_axis = 2,
      .z_axis_sign = 0xFF,
  };
  result |= bma423_set_remap_axes(&remap, dev); // the wrist tilt needs the axes as worn

  result |= bma423_step_detector_enable(BMA4_ENABLE, dev);
  struct bma423_anymotion_config any_motion = {
      .duration = ACCELEROMETER_MOTION_SAMPLES,
      .threshold = ACCELEROMETER_MOTION_THRESHOLD,
      .nomotion_sel = 0, // any-motion
  };
  result |= bma423_set_any_motion_config(&any_motion, dev);
  result |= bma423_anymotion_enable_axis(BMA423_ALL_AXIS_EN, dev); // what turns it on
  result |= bma423_feature_enable(BMA423_STEP_CNTR | BMA423_TILT | BMA423_ANY_MOTION, BMA4_ENABLE, dev);
  result |= bma423_reset_step_counter(dev);

  // Latched, so the status register keeps each event until accelerometer_update reads (and clears) it
  result |= bma4_set_interrupt_mode(BMA4_LATCH_MODE, dev);
  // On the interrupt pin (ACC_INT_1_PIN), high until read: wakes the board from light sleep (power.h). Only motion: steps and tilts are
  // polled, and would wake it on every step
  struct bma4_int_pin_config pin_config = {
      .edge_ctrl = BMA4_LEVEL_TRIGGER,
      .lvl = BMA4_ACTIVE_HIGH,
      .od = BMA4_PUSH_PULL,
      .output_en = BMA4_OUTPUT_ENABLE,
      .input_en = BMA4_INPUT_DISABLE,
  };
  result |= bma4_set_int_pin_config(&pin_config, BMA4_INTR1_MAP, dev);
  result |= bma423_map_interrupt(BMA4_INTR1_MAP, BMA423_ANY_NO_MOTION_INT, BMA4_ENABLE, dev);
  if (result != BMA4_OK) {
    LOG_ERROR("Accelerometer setup failed (%u)", result);
    return false;
  }
  return true;
}

static int16_t prv_to_mg(int16_t value) {
  return (int16_t)((int32_t)value * 1000 / ACCELEROMETER_LSB_PER_G);
}

// As the library's BMA423::getDirection, but UNKNOWN when no axis reads ACCELEROMETER_DIRECTION_MIN_MG.
static AccelerometerDirection prv_get_direction(AccelerometerReading reading) {
  int abs_x = abs(reading.x);
  int abs_y = abs(reading.y);
  int abs_z = abs(reading.z);
  if (MAX(abs_x, MAX(abs_y, abs_z)) < ACCELEROMETER_DIRECTION_MIN_MG) {
    return ACCELEROMETER_DIRECTION_UNKNOWN;
  }
  if (abs_z > abs_x && abs_z > abs_y) {
    return reading.z > 0 ? ACCELEROMETER_DIRECTION_FACE_DOWN : ACCELEROMETER_DIRECTION_FACE_UP;
  }
  if (abs_y > abs_x && abs_y > abs_z) {
    return reading.y > 0 ? ACCELEROMETER_DIRECTION_RIGHT_EDGE : ACCELEROMETER_DIRECTION_LEFT_EDGE;
  }
  return reading.x < 0 ? ACCELEROMETER_DIRECTION_BOTTOM_EDGE : ACCELEROMETER_DIRECTION_TOP_EDGE;
}

static void prv_read_motion(AccelerometerRef accelerometer) {
  struct bma4_accel raw;
  if (bma4_read_accel_xyz(&raw, &accelerometer->dev) != BMA4_OK) {
    return;
  }
  accelerometer->reading = AccelerometerReading{.x = prv_to_mg(raw.x), .y = prv_to_mg(raw.y), .z = prv_to_mg(raw.z)};

  AccelerometerDirection direction = prv_get_direction(accelerometer->reading);
  if (direction == ACCELEROMETER_DIRECTION_UNKNOWN || direction == accelerometer->direction) {
    accelerometer->next_direction = ACCELEROMETER_DIRECTION_UNKNOWN; // a bump, or back where it was
    return;
  }
  if (accelerometer->direction == ACCELEROMETER_DIRECTION_UNKNOWN) {
    accelerometer->direction = direction; // the first: no handler, and nothing to hold against
    return;
  }
  uint32_t now = millis();
  if (direction != accelerometer->next_direction) {
    accelerometer->next_direction = direction;
    accelerometer->next_direction_ms = now;
    return;
  }
  if (now - accelerometer->next_direction_ms < ACCELEROMETER_DIRECTION_HOLD_MS) {
    return;
  }
  accelerometer->next_direction = ACCELEROMETER_DIRECTION_UNKNOWN;
  accelerometer->direction = direction;
  if (accelerometer->options.handlers.did_change_direction) {
    accelerometer->options.handlers.did_change_direction(direction, accelerometer->options.context);
  }
}

static void prv_read_steps(AccelerometerRef accelerometer) {
  uint32_t steps;
  if (bma423_step_counter_output(&steps, &accelerometer->dev) != BMA4_OK || steps == accelerometer->steps) {
    return;
  }
  accelerometer->steps = steps;
  if (accelerometer->options.handlers.did_change_steps) {
    accelerometer->options.handlers.did_change_steps(steps, accelerometer->options.context);
  }
}

static void prv_fire_single_tap(AccelerometerRef accelerometer) {
  accelerometer->has_pending_tap = false;
  accelerometer->tap_count++;
  if (accelerometer->options.handlers.did_tap) {
    accelerometer->options.handlers.did_tap(accelerometer->options.context);
  }
}

static void prv_fire_double_tap(AccelerometerRef accelerometer) {
  accelerometer->has_pending_tap = false;
  accelerometer->double_tap_count++;
  if (accelerometer->options.handlers.did_double_tap) {
    accelerometer->options.handlers.did_double_tap(accelerometer->options.context);
  }
}

static void prv_did_detect_tap(AccelerometerRef accelerometer, uint32_t now) {
  if (accelerometer->has_pending_tap) {
    if (now - accelerometer->pending_tap_ms <= ACCELEROMETER_DOUBLE_TAP_MS) {
      prv_fire_double_tap(accelerometer);
      return;
    }
    prv_fire_single_tap(accelerometer); // too long ago to pair with this one
  }
  accelerometer->has_pending_tap = true;
  accelerometer->pending_tap_ms = now;
}

// One sample, taken at `at` (millis).
static void prv_add_sample(AccelerometerRef accelerometer, int16_t x, int16_t y, int16_t z, uint32_t at) {
  bool had_sample = accelerometer->has_sample;
  int32_t jerk = abs(x - accelerometer->sample_x) + abs(y - accelerometer->sample_y) + abs(z - accelerometer->sample_z);
  accelerometer->has_sample = true;
  accelerometer->sample_x = x;
  accelerometer->sample_y = y;
  accelerometer->sample_z = z;
  if (!had_sample || jerk < ACCELEROMETER_TAP_JERK_MG) {
    return;
  }
  if (accelerometer->has_spike && at - accelerometer->last_spike_ms < ACCELEROMETER_TAP_SHOCK_MS) {
    return; // still ringing from the last tap
  }
  accelerometer->has_spike = true;
  accelerometer->last_spike_ms = at;
  prv_did_detect_tap(accelerometer, at);
}

static int16_t prv_fifo_value(const uint8_t *bytes) {
  return prv_to_mg((int16_t)((uint16_t)bytes[1] << 8 | bytes[0]) >> 4); // 12 bits, left-aligned
}

// Reads the samples queued since the last call; the newest was taken about now.
static void prv_read_fifo(AccelerometerRef accelerometer, uint32_t now) {
  uint8_t address = accelerometer->dev.dev_addr;
  uint8_t length_bytes[2];
  if (prv_read(address, BMA4_FIFO_LENGTH_0_ADDR, length_bytes, 2) != BMA4_OK) {
    return;
  }
  uint16_t frames = ((uint16_t)(length_bytes[1] & 0x3F) << 8 | length_bytes[0]) / ACCELEROMETER_FIFO_FRAME;
  if (frames >= ACCELEROMETER_FIFO_FULL_FRAMES) {
    accelerometer->has_sample = false; // samples were dropped: don't compare across the gap
    accelerometer->fifo_overflows++;
  }
  uint8_t chunk[ACCELEROMETER_FIFO_CHUNK_FRAMES * ACCELEROMETER_FIFO_FRAME];
  uint16_t done = 0;
  while (done < frames) {
    uint16_t count = MIN(frames - done, ACCELEROMETER_FIFO_CHUNK_FRAMES);
    if (prv_read(address, BMA4_FIFO_DATA_ADDR, chunk, count * ACCELEROMETER_FIFO_FRAME) != BMA4_OK) {
      accelerometer->has_sample = false;
      return;
    }
    for (uint16_t i = 0; i < count; i++) {
      const uint8_t *frame = chunk + i * ACCELEROMETER_FIFO_FRAME;
      uint32_t at = now - (uint32_t)(frames - 1 - (done + i)) * ACCELEROMETER_SAMPLE_MS;
      prv_add_sample(accelerometer, prv_fifo_value(frame), prv_fifo_value(frame + 2), prv_fifo_value(frame + 4), at);
    }
    done += count;
  }
}

static void prv_read_events(AccelerometerRef accelerometer) {
  uint16_t status = 0;
  if (bma423_read_int_status(&status, &accelerometer->dev) != BMA4_OK) {
    return;
  }
  if ((status & BMA423_TILT_INT) && accelerometer->options.handlers.did_tilt) {
    accelerometer->options.handlers.did_tilt(accelerometer->options.context);
  }
}

// Logs what went wrong since the last such log, at most every ACCELEROMETER_PROBLEM_LOG_MS: a stuck bus would otherwise
// log on every loop.
static void prv_log_problems(AccelerometerRef accelerometer, uint32_t now) {
  bool has_new = s_bus_errors != accelerometer->logged_bus_errors ||
                 accelerometer->fifo_overflows != accelerometer->logged_fifo_overflows ||
                 accelerometer->raised_after_read != accelerometer->logged_raised_after_read;
  if (!has_new || now - accelerometer->problem_log_ms < ACCELEROMETER_PROBLEM_LOG_MS) {
    return;
  }
  accelerometer->problem_log_ms = now;
  LOG_ERROR("Accelerometer: bus errors %lu (+%lu), FIFO overflows %lu (+%lu), pin still raised after a read %lu (+%lu)",
            (unsigned long)s_bus_errors, (unsigned long)(s_bus_errors - accelerometer->logged_bus_errors),
            (unsigned long)accelerometer->fifo_overflows,
            (unsigned long)(accelerometer->fifo_overflows - accelerometer->logged_fifo_overflows),
            (unsigned long)accelerometer->raised_after_read,
            (unsigned long)(accelerometer->raised_after_read - accelerometer->logged_raised_after_read));
  accelerometer->logged_bus_errors = s_bus_errors;
  accelerometer->logged_fifo_overflows = accelerometer->fifo_overflows;
  accelerometer->logged_raised_after_read = accelerometer->raised_after_read;
}

AccelerometerRef accelerometer_init(AccelerometerOptions options) {
  uint32_t start = millis();
  ALLOC_REF(AccelerometerRef, accelerometer);
  accelerometer->options = options;
  pinMode(ACC_INT_1_PIN, INPUT); // the sensor drives it
  if (!prv_configure(accelerometer)) {
    accelerometer_deinit(accelerometer);
    return NULL;
  }
  LOG_INFO("Accelerometer ready in %lu ms", (unsigned long)(millis() - start));
  return accelerometer;
}

void accelerometer_update(AccelerometerRef accelerometer) {
  if (!accelerometer) {
    return;
  }
  uint32_t now = millis();
  // Raised: something to read, and it may have woken the board, which would wake again at once if it slept now
  bool is_raised = digitalRead(ACC_INT_1_PIN) == HIGH;
  bool should_read_fifo = is_raised || !accelerometer->has_read || now - accelerometer->fifo_read_ms >= ACCELEROMETER_FIFO_POLL_MS;
  if (!accelerometer->is_low_power && should_read_fifo) { // low power queues nothing
    accelerometer->fifo_read_ms = now;
    prv_read_fifo(accelerometer, now);
  }
  if (accelerometer->has_pending_tap && now - accelerometer->pending_tap_ms > ACCELEROMETER_DOUBLE_TAP_MS) {
    prv_fire_single_tap(accelerometer); // no second tap came
  }
  if (!is_raised && accelerometer->has_read && now - accelerometer->read_ms < ACCELEROMETER_POLL_MS) {
    return;
  }
  accelerometer->has_read = true;
  accelerometer->read_ms = now;
  prv_read_motion(accelerometer);
  prv_read_steps(accelerometer);
  prv_read_events(accelerometer);
  if (is_raised && digitalRead(ACC_INT_1_PIN) == HIGH) {
    accelerometer->raised_after_read++; // the board would wake again at once
  }
  prv_log_problems(accelerometer, now);
}

AccelerometerReading accelerometer_get_reading(AccelerometerRef accelerometer) {
  return accelerometer ? accelerometer->reading : AccelerometerReading{};
}

AccelerometerDirection accelerometer_get_direction(AccelerometerRef accelerometer) {
  return accelerometer ? accelerometer->direction : ACCELEROMETER_DIRECTION_UNKNOWN;
}

uint32_t accelerometer_get_steps(AccelerometerRef accelerometer) {
  return accelerometer ? accelerometer->steps : 0;
}

bool accelerometer_is_busy(AccelerometerRef accelerometer) {
  return accelerometer ? accelerometer->has_pending_tap || accelerometer->next_direction != ACCELEROMETER_DIRECTION_UNKNOWN : false;
}

void accelerometer_set_low_power(AccelerometerRef accelerometer, bool is_low_power) {
  if (!accelerometer || is_low_power == accelerometer->is_low_power) {
    return;
  }
  uint16_t result = prv_set_power(accelerometer, is_low_power);
  LOG_INFO("Accelerometer: %s power%s", is_low_power ? "low" : "normal", result == BMA4_OK ? "" : ", failed");
}

uint32_t accelerometer_get_bus_error_count(AccelerometerRef accelerometer) {
  return accelerometer ? s_bus_errors : 0;
}

uint32_t accelerometer_get_tap_count(AccelerometerRef accelerometer) {
  return accelerometer ? accelerometer->tap_count : 0;
}

uint32_t accelerometer_get_double_tap_count(AccelerometerRef accelerometer) {
  return accelerometer ? accelerometer->double_tap_count : 0;
}

void accelerometer_reset_steps(AccelerometerRef accelerometer) {
  if (!accelerometer) {
    return;
  }
  bma423_reset_step_counter(&accelerometer->dev);
}

float accelerometer_get_temperature(AccelerometerRef accelerometer) {
  if (!accelerometer) {
    return 0;
  }
  int32_t temperature;
  if (bma4_get_temperature(&temperature, BMA4_DEG, &accelerometer->dev) != BMA4_OK) {
    return 0;
  }
  return (float)temperature / BMA4_SCALE_TEMP;
}

const char *accelerometer_get_direction_name(AccelerometerDirection direction) {
  if (direction < 0 || direction >= (int)(sizeof(s_direction_names) / sizeof(s_direction_names[0]))) {
    return NULL;
  }
  return s_direction_names[direction];
}

void accelerometer_deinit(AccelerometerRef accelerometer) {
  if (!accelerometer) {
    return;
  }
  free(accelerometer);
}
