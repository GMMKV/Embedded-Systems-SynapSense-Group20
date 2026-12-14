#include "freq.h"
#include <arduinoFFT.h>

static float vReal[WINDOW_N];
static float vImag[WINDOW_N];
static float power[WINDOW_N / 2 + 1];//summed |X[k]|^2 across axes, bins 0..WINDOW_N/2
static ArduinoFFT<float> FFT(vReal, vImag, WINDOW_N, (float)SAMPLE_RATE_HZ);

//Harmonic check:
//true = if there is also a strong peak at HALF the strongest frequency, the
//strongest peak is a 2x harmonic (echo) of it: report the lower frequency.
//Either way, periodicity counts the rhythm's energy at 1x, 2x and 3x.
//Added after the metronome test: a fast-out / slow-back stroke at 3 Hz
//read as ~5.9 Hz with Per ~0.5 because its energy was split between
//3 Hz and 6 Hz.
//false = off (report the strongest peak only, the earlier behaviour).
#define HARMONIC_CHECK true
#define HARMONIC_RATIO 0.3f //half-freq peak needs >= 30% of the main peak's power
#define HARMONIC_COUNT 3 //periodicity counts the rhythm at 1x, 2x and 3x
#define HARMONIC_GATE 0.1f //a 2x/3x peak counts if >= 10% of the rhythm's power

//Tremor: tensed muscles (e.g. the stiff tonic phase before clonic jerking) shake
//with a small, fast vibration of roughly 8-12 Hz. tremorRms measures how much of
//the movement is faster than TREMOR_LO_HZ, i.e. well above the 2-5.5 Hz seizure band.
#define TREMOR_LO_HZ 6.0f

static float mean_of(const float a[WINDOW_N]) {
  float m = 0;
  for (int i = 0; i < WINDOW_N; i++) {
    m += a[i];
  }
  return m / WINDOW_N;
}

//FFT one mean-removed axis, add its power spectrum; returns the axis variance.
static float add_axis_power(const float a[WINDOW_N]) {
  float m = mean_of(a);
  float var = 0;
  for (int i = 0; i < WINDOW_N; i++) {
    vReal[i] = a[i] - m;
    vImag[i] = 0.0f;
    var += vReal[i] * vReal[i];
  }
  FFT.windowing(FFTWindow::Hamming, FFTDirection::Forward);
  FFT.compute(FFTDirection::Forward);
  FFT.complexToMagnitude();
  for (int k = 0; k <= WINDOW_N / 2; k++) {
    power[k] += vReal[k] * vReal[k];
  }
  return var / WINDOW_N;
}

//Strongest non-DC bin in lo..hi (clamped to 1..WINDOW_N/2); -1 if the range is empty
static int strongest_bin(int lo, int hi) {
  if (lo < 1) {
    lo = 1;
  }
  if (hi > WINDOW_N / 2) {
    hi = WINDOW_N / 2;
  }
  int best = -1;
  for (int k = lo; k <= hi; k++) {
    if (best < 0 || power[k] > power[best]) {
      best = k;
    }
  }
  return best;
}

//Power in bins k-1..k+1, skipping bins already counted (so overlaps aren't doubled)
static float band_power(int k, bool used[]) {
  float s = 0.0f;
  for (int j = k - 1; j <= k + 1; j++) {
    if (j >= 1 && j <= WINDOW_N / 2 && !used[j]) {
      s += power[j];
      used[j] = true;
    }
  }
  return s;
}

//RMS of the signal's content at or above lo_hz, from power[] (all 3 axes summed).
//Converts FFT power back to the input's units: undoes the Hamming window's
//energy loss and counts each bin twice (positive and negative frequency).
static float rms_above(float lo_hz) {
  float window_energy = 0.0f;//sum of w[i]^2 for the Hamming window
  for (int i = 0; i < WINDOW_N; i++) {
    float w = 0.54f - 0.46f * cosf(2.0f * (float)PI * i / (WINDOW_N - 1));
    window_energy += w * w;
  }

  int lo = (int)ceilf(lo_hz * WINDOW_N / SAMPLE_RATE_HZ);//first bin at or above lo_hz
  if (lo < 1) {
    lo = 1;
  }
  float s = 0.0f;
  for (int k = lo; k <= WINDOW_N / 2; k++) {
    s += power[k];
  }
  return sqrtf(2.0f * s / (WINDOW_N * window_energy));
}

Spectrum analyze_spectrum(const float x[WINDOW_N], const float y[WINDOW_N], const float z[WINDOW_N], float noise_floor) {
  for (int k = 0; k <= WINDOW_N / 2; k++) {
    power[k] = 0.0f;
  }
  float var = add_axis_power(x) + add_axis_power(y) + add_axis_power(z);

  Spectrum out = {0.0f, 0.0f, 0.0f};
  out.tremorRms = rms_above(TREMOR_LO_HZ);
  //the window is effectively flat if the variance is below the noise floor.
  if (var < noise_floor * noise_floor) {
    return out;
  }

  float total = 0.0f;//all power except DC (bin 0)
  for (int k = 1; k <= WINDOW_N / 2; k++) {
    total += power[k];
  }
  if (total <= 0.0f) {
    return out;
  }

  int peak = strongest_bin(1, WINDOW_N / 2);
  bool used[WINDOW_N / 2 + 1] = {false};
  float inPeak = band_power(peak, used);//strongest bin and its two neighbours

  //Put the combined magnitude spectrum back in vReal for majorPeak()
  for (int k = 0; k <= WINDOW_N / 2; k++) {
    vReal[k] = sqrtf(power[k]);
  }
  for (int k = WINDOW_N / 2 + 1; k < WINDOW_N; k++) {
    vReal[k] = 0.0f;
  }
  float freq = FFT.majorPeak();//interpolated frequency of the strongest peak

  if (HARMONIC_CHECK) {
    //1) Is the strongest peak really a 2x echo? Look for a peak at half its bin:
    //candidates h with 2h within one bin of the peak, not the peak's own neighbours.
    int fund = peak;//bin of the real rhythm (fundamental)
    int lo = peak / 2;
    int hi = (peak + 1) / 2;
    if (hi > peak - 2) {
      hi = peak - 2;
    }
    int half = strongest_bin(lo, hi);
    if (half >= 1 && power[half] >= HARMONIC_RATIO * power[peak]) {
      fund = half;
      freq /= 2.0f;//the real rhythm is the lower one
    }

    //2) A sharp or lopsided stroke spreads its energy over 1x, 2x and 3x the
    //rhythm. All of it belongs to the same rhythm, so count it in periodicity.
    //A harmonic only counts if there is a real peak there.
    inPeak += band_power(fund, used);
    for (int m = 2; m <= HARMONIC_COUNT; m++) {
      int h = strongest_bin(fund * m - 1, fund * m + 1);
      if (fund * m <= WINDOW_N / 2 && h >= 1 && power[h] >= HARMONIC_GATE * power[fund]) {
        inPeak += band_power(h, used);
      }
    }
    inPeak += band_power(peak, used);//no-op unless the 2x bin was off by one
  }

  out.periodicity = inPeak / total;
  if (freq < 0.0f) {
    out.freq = 0.0f;
  }
  else {
    out.freq = freq;
  }
  return out;
}

float dynamic_acc_rms(const float ax[WINDOW_N], const float ay[WINDOW_N], const float az[WINDOW_N]) {
  float mx = mean_of(ax);
  float my = mean_of(ay);
  float mz = mean_of(az);
  float s = 0;
  for (int i = 0; i < WINDOW_N; i++) {
    float dx = ax[i] - mx;
    float dy = ay[i] - my;
    float dz = az[i] - mz;
    s += dx * dx + dy * dy + dz * dz;
  }
  return sqrtf(s / WINDOW_N);
}
