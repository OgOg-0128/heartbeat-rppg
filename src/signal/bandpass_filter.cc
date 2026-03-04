#include "heartbeat/signal/bandpass_filter.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace heartbeat {
namespace bandpass {
namespace {

// Biquad IIR section coefficients (a0 normalised to 1).
struct Biquad {
  double b0, b1, b2;  // feed-forward
  double a1, a2;      // feedback
};

// 2nd-order Butterworth low-pass biquad (bilinear-transform design).
Biquad make_lowpass(double fc, double fs) {
  const double K    = std::tan(M_PI * fc / fs);
  const double K2   = K * K;
  const double norm = K2 + M_SQRT2 * K + 1.0;
  return {K2 / norm,
          2.0 * K2 / norm,
          K2 / norm,
          2.0 * (K2 - 1.0) / norm,
          (K2 - M_SQRT2 * K + 1.0) / norm};
}

// 2nd-order Butterworth high-pass biquad (bilinear-transform design).
Biquad make_highpass(double fc, double fs) {
  const double K    = std::tan(M_PI * fc / fs);
  const double K2   = K * K;
  const double norm = K2 + M_SQRT2 * K + 1.0;
  return {1.0 / norm,
          -2.0 / norm,
          1.0 / norm,
          2.0 * (K2 - 1.0) / norm,
          (K2 - M_SQRT2 * K + 1.0) / norm};
}

// Single forward pass of a biquad IIR filter with zero initial conditions.
std::vector<double> apply_biquad(const Biquad& q,
                                 const std::vector<double>& x) {
  const int N = static_cast<int>(x.size());
  std::vector<double> y(N);
  double x1 = 0.0, x2 = 0.0, y1 = 0.0, y2 = 0.0;
  for (int i = 0; i < N; ++i) {
    y[i] = q.b0 * x[i] + q.b1 * x1 + q.b2 * x2 - q.a1 * y1 - q.a2 * y2;
    x2 = x1;  x1 = x[i];
    y2 = y1;  y1 = y[i];
  }
  return y;
}

// Zero-phase forward-backward filtering (equivalent to scipy.signal.filtfilt).
std::vector<double> filtfilt(const Biquad& q, const std::vector<double>& x) {
  auto y = apply_biquad(q, x);
  std::reverse(y.begin(), y.end());
  y = apply_biquad(q, y);
  std::reverse(y.begin(), y.end());
  return y;
}

}  // namespace

std::vector<double> filter(const std::vector<double>& signal,
                           double fps, double f_lo, double f_hi) {
  if (static_cast<int>(signal.size()) < 4) return signal;
  // f_lo <= 0 means no high-pass: apply low-pass only.
  auto y = (f_lo > 0.0) ? filtfilt(make_highpass(f_lo, fps), signal) : signal;
  return filtfilt(make_lowpass(f_hi, fps), y);
}

}  // namespace bandpass
}  // namespace heartbeat
