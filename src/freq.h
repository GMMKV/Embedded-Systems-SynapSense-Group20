#pragma once
#include "feature_types.h"//WINDOW_N, SAMPLE_RATE_HZ

//Frequency analysis on one window of 3-axis data (accel in g or gyro in dps).
//Each axis has its own mean (gravity / gyro bias) removed first.

struct Spectrum {
  float freq;//Hz: dominant frequency (majorPeak), 0 for a flat window
  float periodicity;//0-1: power in the peak bin +/-1 / total power (DC excluded), 0 for a flat window
  float tremorRms;//RMS of the fast part (>= TREMOR_LO_HZ) in the input's units (dps for gyro); computed even for a flat window, so a small tremor still shows
};

//Per-axis FFT, power spectra summed across axes, so the result doesn't depend on
//board orientation. noise_floor is in the input's units (g or dps): if the
//signal's standard deviation is below it, the window counts as flat (freq 0).
Spectrum analyze_spectrum(const float x[WINDOW_N], const float y[WINDOW_N], const float z[WINDOW_N], float noise_floor);

//RMS of the gravity-removed acceleration vector (g).
float dynamic_acc_rms(const float ax[WINDOW_N], const float ay[WINDOW_N], const float az[WINDOW_N]);
