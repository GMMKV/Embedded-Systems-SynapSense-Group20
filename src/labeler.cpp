#include "labeler.h"

// Starting thresholds — tune with real recordings.
const float STILL_ACC_MAX  = 0.1f;  // g     : below = not moving
const float STILL_GYRO_MAX = 5.0f;   // dps   : below = not rotating
const float ACTIVITY_ACC   = 0.05f;  // g     : above = real movement
const float GYRO_HIGH      = 15.0f;  // dps   : above = confirms shaking
const float BAND_LO_HZ     = 1.8f;   // Hz    : rhythmic band (inclusive)
const float BAND_HI_HZ     = 6.5f;
const float SLOW_LO_HZ     = 0.5f;   // Hz    : slowed clonic rhythm goes down to ~0.5 Hz
const float PERIODICITY_MIN = 0.6f;  // 0-1 : at least = one clear rhythm (inclusive)

Label label_window(const Features& f) {
  if (f.sat > 0) {
    return INVALID;
  }

  if (f.accRms < STILL_ACC_MAX && f.gyroRms < STILL_GYRO_MAX) {
    return STILL;
  }

  bool inBand   = f.freq >= BAND_LO_HZ && f.freq <= BAND_HI_HZ;   // false for NaN
  bool periodic = f.periodicity >= PERIODICITY_MIN;
  bool strong   = f.accRms > ACTIVITY_ACC && f.gyroRms > GYRO_HIGH;
  if (strong && inBand && periodic) {
    return RHYTHMIC;
  }

  // Same rhythm checks, but slower than the band (also matches walking; the FSM decides)
  bool inSlow = f.freq >= SLOW_LO_HZ && f.freq < BAND_LO_HZ;
  if (strong && inSlow && periodic) {
    return RHYTHMIC_SLOW;
  }

  return ACTIVE;
}
