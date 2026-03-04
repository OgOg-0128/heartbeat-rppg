#ifndef HEARTBEAT_SIGNAL_DFT_UTILS_H_
#define HEARTBEAT_SIGNAL_DFT_UTILS_H_

#include <vector>

namespace heartbeat {
namespace dft {

// Computes the one-sided power spectrum (|DFT|²) of a real-valued signal
// using a direct O(N²) DFT. Returns N/2 + 1 values (frequency bins 0…N/2).
//
// This implementation is intentionally simple: for the buffer sizes used
// in rPPG (fps × 10 s, typically ≤ 300 samples), the O(N²) cost is
// negligible and avoids any third-party FFT dependency.
std::vector<double> power_spectrum(const std::vector<double>& signal);

// Returns the sample standard deviation of |v| (Bessel-corrected, N-1).
// Returns 0.0 when |v| has fewer than 2 elements.
double stddev(const std::vector<double>& v);

}  // namespace dft
}  // namespace heartbeat

#endif  // HEARTBEAT_SIGNAL_DFT_UTILS_H_
