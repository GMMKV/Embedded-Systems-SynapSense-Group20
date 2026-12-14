#include "labeler.h"

//Starting thresholds — tune with real recordings.
const float STILL_ACC_MAX = 0.1f; //g: below = not moving
const float STILL_GYRO_MAX = 5.0f; //dps: below = not rotating
const float ACTIVITY_ACC = 0.05f; //g: above = real movement
const float GYRO_HIGH = 15.0f; //dps: above = confirms shaking
const float BAND_LO_HZ = 2.0f; //Hz: rhythmic band (inclusive)
const float BAND_HI_HZ = 5.5f;
const float SLOW_LO_HZ = 0.5f; //Hz: slowed clonic rhythm goes down to ~0.5 Hz
const float PERIODICITY_MIN = 0.6f; //0-1: at least = one clear rhythm (inclusive)

//STIFF (tonic phase): the arm hardly moves, but tensed muscles add a small fast
//tremor (~8-12 Hz). Board tests 2026-12-13: tensing gave Tremor 1.5-7 dps that was
//most of the movement; resting stayed below 1 dps, but just sitting sometimes
//reached 1-2.4 dps, so TREMOR_MIN was raised from 1.5 to 2.0.
const float STIFF_GYRO_MAX = 10.0f; //dps: above = the arm is really moving, not just tensed
const float STIFF_ACC_MAX = 0.05f; //g: same, for acceleration
const float TREMOR_MIN = 2.0f; //dps: at least this much fast shaking
const float TREMOR_SHARE_MIN = 0.5f; //tremor must be >= half of Gyro RMS (fast shaking dominates)

Label label_window(const Features& f) {
  if (f.sat > 0) {
    return INVALID;
  }

  //Checked before STILL: a tensed arm also passes the STILL test
  bool small_movement = f.gyroRms < STIFF_GYRO_MAX && f.accRms < STIFF_ACC_MAX;
  bool tremor = f.tremorRms >= TREMOR_MIN && f.tremorRms >= TREMOR_SHARE_MIN * f.gyroRms;
  if (small_movement && tremor) {
    return STIFF;
  }

  if (f.accRms < STILL_ACC_MAX && f.gyroRms < STILL_GYRO_MAX) {
    return STILL;
  }

  bool inBand = f.freq >= BAND_LO_HZ && f.freq <= BAND_HI_HZ; //false for NaN
  bool periodic = f.periodicity >= PERIODICITY_MIN;
  bool strong = f.accRms > ACTIVITY_ACC && f.gyroRms > GYRO_HIGH;
  if (strong && inBand && periodic) {
    return RHYTHMIC;
  }

  //Same rhythm checks, but slower than the band (also matches walking; the FSM decides)
  bool inSlow = f.freq >= SLOW_LO_HZ && f.freq < BAND_LO_HZ;
  if (strong && inSlow && periodic) {
    return RHYTHMIC_SLOW;
  }

  return ACTIVE;
}
