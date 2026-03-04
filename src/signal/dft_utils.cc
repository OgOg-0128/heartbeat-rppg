#include "heartbeat/signal/dft_utils.h"

#include <cmath>
#include <numeric>

namespace heartbeat {
namespace dft {

std::vector<double> power_spectrum(const std::vector<double>& signal) {
  const int N = static_cast<int>(signal.size());
  // One-sided spectrum: bins 0 … N/2.
  const int half = N / 2 + 1;
  std::vector<double> power(half, 0.0);

  for (int k = 0; k < half; ++k) {
    double re = 0.0;
    double im = 0.0;
    const double angle = -2.0 * M_PI * k / N;
    for (int n = 0; n < N; ++n) {
      re += signal[n] * std::cos(angle * n);
      im += signal[n] * std::sin(angle * n);
    }
    power[k] = re * re + im * im;
  }

  return power;
}

double stddev(const std::vector<double>& v) {
  const int N = static_cast<int>(v.size());
  if (N < 2) return 0.0;
  const double mean = std::accumulate(v.begin(), v.end(), 0.0) / N;
  double sq_sum = 0.0;
  for (double x : v) sq_sum += (x - mean) * (x - mean);
  return std::sqrt(sq_sum / (N - 1));  // sample (Bessel-corrected) std dev
}

}  // namespace dft
}  // namespace heartbeat
