#ifndef HEARTBEAT_RPPG_I_RPPG_ALGORITHM_H_
#define HEARTBEAT_RPPG_I_RPPG_ALGORITHM_H_

#include <optional>
#include <string>
#include <vector>

#include "heartbeat/signal/rgb_sample.h"

namespace heartbeat {

// IRppgAlgorithm is the strategy interface for rPPG heart-rate algorithms.
//
// Design contract:
//   - compute() receives a snapshot of the full RGB signal buffer (oldest
//     sample first) and the camera frame rate. It returns the estimated BPM
//     or std::nullopt when the estimate is not yet reliable.
//   - Implementations MUST NOT depend on OpenCV or MediaPipe.
//     They may only use the C++ standard library and heartbeat/signal/.
//   - Implementations SHOULD be stateless. Buffer management (accumulation,
//     eviction) is the responsibility of RppgPipeline, not the algorithm.
//
// To add a new algorithm:
//   1. Create a class that inherits IRppgAlgorithm.
//   2. Implement compute(), min_samples(), and name().
//   3. Pass an instance to RppgPipeline at construction time.
class IRppgAlgorithm {
 public:
  virtual ~IRppgAlgorithm() = default;

  // Estimates BPM from |samples| (ordered oldest→newest) at |fps| Hz.
  // Returns std::nullopt when the result would be unreliable (e.g. too few
  // samples, degenerate signal).
  virtual std::optional<double> compute(
      const std::vector<RgbSample>& samples, double fps) const = 0;

  // Minimum number of samples required before compute() can produce a valid
  // result. RppgPipeline uses this value to gate compute() calls.
  virtual int min_samples(double fps) const = 0;

  // Human-readable algorithm name (used for logging and UI display).
  virtual std::string name() const = 0;
};

}  // namespace heartbeat

#endif  // HEARTBEAT_RPPG_I_RPPG_ALGORITHM_H_
