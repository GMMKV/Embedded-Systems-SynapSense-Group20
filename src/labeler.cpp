#include "labeler.h"

// Starting thresholds — tune with real recordings.
const float STILL_ACC_MAX  = 0.02f;  // g     : below = not moving
const float STILL_GYRO_MAX = 5.0f;   // dps   : below = not rotating
const float ACTIVITY_ACC   = 0.10f;  // g     : above = real movement
const float GYRO_HIGH      = 30.0f;  // dps   : above = confirms shaking
const float BAND_LO_HZ     = 2.0f;   // Hz    : rhythmic band (inclusive)
const float BAND_HI_HZ     = 8.0f;
const float PERIODICITY_MIN = 0.6f;  // 0-1 : at least = one clear rhythm (inclusive)

Label label_window(const Features& f) {
  if (f.sat > 0) return INVALID;

  if (f.accRms < STILL_ACC_MAX && f.gyroRms < STILL_GYRO_MAX) return STILL;

  bool inBand   = f.freq >= BAND_LO_HZ && f.freq <= BAND_HI_HZ;   // false for NaN
  bool periodic = f.periodicity >= PERIODICITY_MIN;
  if (f.accRms > ACTIVITY_ACC && inBand && periodic && f.gyroRms > GYRO_HIGH) return RHYTHMIC;

  return ACTIVE;
}
