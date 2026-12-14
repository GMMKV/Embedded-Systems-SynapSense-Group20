#pragma once
//Plain types shared by firmware and host-side tests (no Arduino includes).

#define SAMPLE_RATE_HZ 52 //sample rate, Hz
#define WINDOW_N 64 //samples per window (~1.23 s); power of 2 for the FFT

struct Features {
  float accRms; //g: RMS of gravity-removed acceleration
  float gyroRms; //dps: RMS of rotation rate
  float freq; //Hz: dominant movement frequency (0 for a flat window)
  float periodicity; //0-1: share of movement energy at that frequency
  float tremorRms; //dps: RMS of the fast (>= 6 Hz) shaking, e.g. tensed muscles (same source as freq)
  int sat; //number of saturated raw samples
};
