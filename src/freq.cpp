#include "freq.h"
#include <arduinoFFT.h>

static float vReal[N];
static float vImag[N];
static float power[N / 2 + 1];   // summed |X[k]|^2 across axes, bins 0..N/2
static ArduinoFFT<float> FFT(vReal, vImag, N, (float)FS);

static float mean_of(const float a[N]) {
  float m = 0;
  for (int i = 0; i < N; i++) m += a[i];
  return m / N;
}

// FFT one mean-removed axis, add its power spectrum; returns the axis variance.
static float add_axis_power(const float a[N]) {
  float m = mean_of(a), var = 0;
  for (int i = 0; i < N; i++) {
    vReal[i] = a[i] - m;
    vImag[i] = 0.0f;
    var += vReal[i] * vReal[i];
  }
  FFT.windowing(FFTWindow::Hamming, FFTDirection::Forward);
  FFT.compute(FFTDirection::Forward);
  FFT.complexToMagnitude();
  for (int k = 0; k <= N / 2; k++) power[k] += vReal[k] * vReal[k];
  return var / N;
}

// Share of non-DC power in the strongest bin and its two neighbours (0-1).
static float peak_share() {
  int peak = 1;
  float total = 0.0f;
  for (int k = 1; k <= N / 2; k++) {
    total += power[k];
    if (power[k] > power[peak]) peak = k;
  }
  if (total <= 0.0f) return 0.0f;

  float inPeak = 0.0f;
  for (int k = peak - 1; k <= peak + 1; k++)
    if (k >= 1 && k <= N / 2) inPeak += power[k];
  return inPeak / total;
}

Spectrum analyze_accel(const float ax[N], const float ay[N], const float az[N]) {
  for (int k = 0; k <= N / 2; k++) power[k] = 0.0f;
  float var = add_axis_power(ax) + add_axis_power(ay) + add_axis_power(az);

  Spectrum out = {0.0f, 0.0f};
  // the window is effectively flat if the variance is below the noise floor.
  const float NOISE_FLOOR_G = 0.03f;
  if (var < NOISE_FLOOR_G * NOISE_FLOOR_G) return out; 

  out.periodicity = peak_share();

  // Put the combined magnitude spectrum back in vReal for majorPeak()
  for (int k = 0; k <= N / 2; k++) vReal[k] = sqrtf(power[k]);
  for (int k = N / 2 + 1; k < N; k++) vReal[k] = 0.0f;
  out.freq = FFT.majorPeak();
  if (out.freq < 0.0f) out.freq = 0.0f;
  return out;
}

float dynamic_acc_rms(const float ax[N], const float ay[N], const float az[N]) {
  float mx = mean_of(ax), my = mean_of(ay), mz = mean_of(az), s = 0;
  for (int i = 0; i < N; i++) {
    float dx = ax[i] - mx, dy = ay[i] - my, dz = az[i] - mz;
    s += dx*dx + dy*dy + dz*dz;
  }
  return sqrtf(s / N);
}
