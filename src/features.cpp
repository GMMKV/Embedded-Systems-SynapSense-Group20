#include "features.h"
#include "freq.h"

//Where Frequency and Periodicity come from:
//true = gyroscope (rotation rate).
//movement made the accelerometer report 2x the real rate (e.g. 6 Hz for
//3 Hz) and split Periodicity below 0.6, because acceleration exaggerates the
//sharp stop/reverse at each end of a stroke.
//false = accelerometer (the original behaviour). Set to false to go back.
//Accel RMS and Gyro RMS are computed the same way either way.
#define FREQ_FROM_GYRO true

#define ACC_NOISE_FLOOR_G 0.03f //below = flat window (accel source)
#define GYRO_NOISE_FLOOR_DPS 3.0f //below = flat window (gyro source); still ~2 dps
#define SAT_LIMIT 32760 //raw values at or beyond +-this are saturated

static float ax[WINDOW_N], ay[WINDOW_N], az[WINDOW_N]; //accel per axis, in g
static float gx[WINDOW_N], gy[WINDOW_N], gz[WINDOW_N]; //gyro per axis, in dps

//Convert raw accel counts to g, one array per axis
static void computeAccAxes(const int16_t buf[WINDOW_N][6], LSM6DS3 &imu) {
  for (int i = 0; i < WINDOW_N; i++) {
    ax[i] = imu.calcAccel(buf[i][3]);
    ay[i] = imu.calcAccel(buf[i][4]);
    az[i] = imu.calcAccel(buf[i][5]);
  }
}

//1. Accel RMS of the gravity-removed vector (each axis's mean removed)
static float featAccRms() {
  return dynamic_acc_rms(ax, ay, az);
}

//Convert raw gyro counts to dps, one array per axis
static void computeGyroAxes(const int16_t buf[WINDOW_N][6], LSM6DS3 &imu) {
  for (int i = 0; i < WINDOW_N; i++) {
    gx[i] = imu.calcGyro(buf[i][0]);
    gy[i] = imu.calcGyro(buf[i][1]);
    gz[i] = imu.calcGyro(buf[i][2]);
  }
}

//2. Gyro RMS (dps)
static float featGyroRms() {
  float s = 0;
  for (int i = 0; i < WINDOW_N; i++) {
    s += gx[i] * gx[i] + gy[i] * gy[i] + gz[i] * gz[i];
  }
  return sqrtf(s / WINDOW_N);
}

//3. Saturated sample count (raw values near ±full scale)
static int featSat(const int16_t buf[WINDOW_N][6]) {
  int n = 0;
  for (int i = 0; i < WINDOW_N; i++) {
    for (int j = 0; j < 6; j++) {
      if (buf[i][j] >= SAT_LIMIT || buf[i][j] <= -SAT_LIMIT) {
        n++;
      }
    }
  }
  return n;
}

Features computeAll(const int16_t buf[WINDOW_N][6], LSM6DS3 &imu) {
  computeAccAxes(buf, imu);
  computeGyroAxes(buf, imu);
  Features f;
  f.accRms = featAccRms();
  f.gyroRms = featGyroRms();
  f.sat = featSat(buf);

  //4. dominant frequency + periodicity
  Spectrum sp;
  if (FREQ_FROM_GYRO) {
    sp = analyze_spectrum(gx, gy, gz, GYRO_NOISE_FLOOR_DPS);
  }
  else {
    sp = analyze_spectrum(ax, ay, az, ACC_NOISE_FLOOR_G);
  }
  f.freq = sp.freq;
  f.periodicity = sp.periodicity;
  f.tremorRms = sp.tremorRms;
  return f;
}

WindowSummary compute_window_summary(const Features& f) {
  WindowSummary s;
  s.label = ACTIVE; //overwritten by label_window()
  s.domFreqHz = f.freq;
  s.energy = f.accRms;
  s.periodicity = f.periodicity;
  s.fault = f.sat > 0;
  return s;
}
