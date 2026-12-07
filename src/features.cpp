#include "features.h"

static float accMag[N];   // |a| per sample, in g
static float accMean;     // mean |a| over the window

// Helper: fill accMag[] and accMean
static void computeAccMag(const int16_t buf[N][6], LSM6DS3 &imu) {
  accMean = 0;
  for (int i = 0; i < N; i++) {
    float ax = imu.calcAccel(buf[i][3]);
    float ay = imu.calcAccel(buf[i][4]);
    float az = imu.calcAccel(buf[i][5]);
    accMag[i] = sqrtf(ax*ax + ay*ay + az*az);
    accMean += accMag[i];
  }
  accMean /= N;
}

// 1. Accel RMS of the dynamic (gravity-removed) magnitude
static float featAccRms() {
  float s = 0;
  for (int i = 0; i < N; i++) { float d = accMag[i] - accMean; s += d*d; }
  return sqrtf(s / N);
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
  const int16_t LIM = 32760;
  int n = 0;
  for (int i = 0; i < N; i++)
    for (int j = 0; j < 6; j++)
      if (buf[i][j] >= LIM || buf[i][j] <= -LIM) n++;
  return n;
}

Features computeAll(const int16_t buf[N][6], LSM6DS3 &imu) {
  computeAccMag(buf, imu);
  Features f;
  f.accRms  = featAccRms();
  f.gyroRms = featGyroRms(buf, imu);
  f.sat     = featSat(buf);
  return f;
}