#include "features.h"
#include "freq.h"

static float ax[N], ay[N], az[N];   // accel per axis, in g

// Convert raw accel counts to g, one array per axis
static void computeAccAxes(const int16_t buf[N][6], LSM6DS3 &imu) {
  for (int i = 0; i < N; i++) {
    ax[i] = imu.calcAccel(buf[i][3]);
    ay[i] = imu.calcAccel(buf[i][4]);
    az[i] = imu.calcAccel(buf[i][5]);
  }
}

// 1. Accel RMS of the gravity-removed vector (each axis's mean removed)
static float featAccRms() {
  return dynamic_acc_rms(ax, ay, az);
}

// 2. Gyro RMS (dps)
static float featGyroRms(const int16_t buf[N][6], LSM6DS3 &imu) {
  float s = 0;
  for (int i = 0; i < N; i++) {
    float gx = imu.calcGyro(buf[i][0]);
    float gy = imu.calcGyro(buf[i][1]);
    float gz = imu.calcGyro(buf[i][2]);
    s += gx*gx + gy*gy + gz*gz;
  }
  return sqrtf(s / N);
}

// 3. Saturated sample count (raw values near ±full scale)
static int featSat(const int16_t buf[N][6]) {
  const int16_t SAT_LIMIT = 32760;
  int n = 0;
  for (int i = 0; i < N; i++)
    for (int j = 0; j < 6; j++)
      if (buf[i][j] >= SAT_LIMIT || buf[i][j] <= -SAT_LIMIT) n++;
  return n;
}

Features computeAll(const int16_t buf[N][6], LSM6DS3 &imu) {
  computeAccAxes(buf, imu);
  Features f;
  f.accRms  = featAccRms();
  f.gyroRms = featGyroRms(buf, imu);
  f.sat     = featSat(buf);
  Spectrum sp   = analyze_accel(ax, ay, az);   // 4. dominant frequency + periodicity
  f.freq        = sp.freq;
  f.periodicity = sp.periodicity;
  return f;
}

WindowSummary compute_window_summary(const Features& f) {
  WindowSummary s;
  s.label       = ACTIVE;        // overwritten by label_window()
  s.domFreqHz   = f.freq;
  s.energy      = f.accRms;
  s.periodicity = f.periodicity;
  s.fault       = f.sat > 0;
  return s;
}
