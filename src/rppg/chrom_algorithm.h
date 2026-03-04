#ifndef HEARTBEAT_RPPG_CHROM_ALGORITHM_H_
#define HEARTBEAT_RPPG_CHROM_ALGORITHM_H_

#include <string>

#include "heartbeat/rppg/i_rppg_algorithm.h"

namespace heartbeat {

// ChromAlgorithm implements the CHROM (Chrominance-based rPPG) algorithm.
//
// Reference:
//   de Haan, G., & Jeanne, V. (2013). "Robust Pulse Rate From
//   Chrominance-Based rPPG." IEEE Transactions on Biomedical Engineering,
//   60(10), 2878–2886.
//
// Algorithm summary:
//   1. Normalise each RGB channel by its temporal mean.
//   2. Compute chrominance signals X = 3Rn - 2Gn and Y = 1.5Rn + Gn - 1.5Bn.
//   3. Combine into a pulse signal S = X - α·Y (α = std(X)/std(Y)) to
//      suppress specular-reflection noise.
//   4. Apply a Hanning window and compute the power spectrum via DFT.
//   5. Find the dominant frequency in 0.7–4.0 Hz (42–240 BPM) and convert
//      to BPM.
//
// This class has no dependency on OpenCV or MediaPipe and can be unit-tested
// without any hardware, Docker container, or display.
class ChromAlgorithm : public IRppgAlgorithm {
 public:
  std::optional<double> compute(
      const std::vector<RgbSample>& samples, double fps) const override;

  // Requires at least fps * 2 seconds of samples (2-second warm-up).
  int min_samples(double fps) const override;

  std::string name() const override { return "CHROM"; }
};

}  // namespace heartbeat

#endif  // HEARTBEAT_RPPG_CHROM_ALGORITHM_H_
