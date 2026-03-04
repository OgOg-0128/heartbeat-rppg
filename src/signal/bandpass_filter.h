#ifndef HEARTBEAT_SIGNAL_BANDPASS_FILTER_H_
#define HEARTBEAT_SIGNAL_BANDPASS_FILTER_H_

#include <vector>

namespace heartbeat {
namespace bandpass {

// Applies a zero-phase 2nd-order Butterworth bandpass filter to |signal|.
//
// Implemented as cascaded high-pass (f_lo) and low-pass (f_hi) biquad
// sections, each applied forward then backward (filtfilt) to eliminate
// phase distortion. The effective roll-off is 4th-order (−80 dB/decade).
//
// |fps|  : sample rate in Hz
// |f_lo| : lower −3 dB cutoff frequency in Hz
// |f_hi| : upper −3 dB cutoff frequency in Hz
//
// Returns the filtered signal (same length as input).
// Returns the input unchanged if it has fewer than 4 samples.
std::vector<double> filter(const std::vector<double>& signal,
                           double fps, double f_lo, double f_hi);

}  // namespace bandpass
}  // namespace heartbeat

#endif  // HEARTBEAT_SIGNAL_BANDPASS_FILTER_H_
