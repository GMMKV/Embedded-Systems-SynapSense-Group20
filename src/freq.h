#pragma once
#include "feature_types.h"   // N, FS

// Accel DSP on one window, axes in g. Each axis has its own mean (gravity) removed first.

struct Spectrum {
  float freq;          // Hz : dominant frequency (majorPeak), 0 for a flat window
  float periodicity;   // 0-1: power in the peak bin +/-1 / total power (DC excluded), 0 for a flat window
};

// Per-axis FFT, power spectra summed across axes, so the result doesn't depend on
// board orientation.
Spectrum analyze_accel(const float ax[N], const float ay[N], const float az[N]);

// RMS of the gravity-removed acceleration vector (g).
float dynamic_acc_rms(const float ax[N], const float ay[N], const float az[N]);
