#include "heartbeat/rppg/chrom_algorithm.h"

#include <cmath>
#include <vector>

#include "gtest/gtest.h"
#include "heartbeat/signal/rgb_sample.h"

namespace heartbeat {
namespace {

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

// Generates a synthetic RGB signal where only the green channel carries the
// sinusoidal pulse. In practice, the green channel has the strongest blood-
// volume signal, and isolating it ensures that CHROM's spectral cancellation
// step (S = X − αY) retains the pulse rather than suppressing it.
std::vector<RgbSample> make_pulse_signal(int n, double fps,
                                          double pulse_hz,
                                          double base_r = 120.0,
                                          double base_g = 90.0,
                                          double base_b = 70.0,
                                          double amplitude = 5.0) {
  std::vector<RgbSample> samples(n);
  for (int i = 0; i < n; ++i) {
    const double pulse = amplitude * std::sin(2.0 * M_PI * pulse_hz * i / fps);
    samples[i] = {base_r,           // R: constant (no pulse component)
                  base_g + pulse,   // G: primary pulse channel
                  base_b};          // B: constant (no pulse component)
  }
  return samples;
}

// ---------------------------------------------------------------------------
// min_samples
// ---------------------------------------------------------------------------

TEST(ChromAlgorithmTest, MinSamplesIsTwoSeconds) {
  ChromAlgorithm algo;
  EXPECT_EQ(algo.min_samples(30.0), 60);
  EXPECT_EQ(algo.min_samples(25.0), 50);
}

// ---------------------------------------------------------------------------
// Edge cases — nullopt expected
// ---------------------------------------------------------------------------

TEST(ChromAlgorithmTest, EmptySamplesReturnsNullopt) {
  ChromAlgorithm algo;
  EXPECT_FALSE(algo.compute({}, 30.0).has_value());
}

TEST(ChromAlgorithmTest, InsufficientSamplesReturnsNullopt) {
  ChromAlgorithm algo;
  const double fps = 30.0;
  // Provide only 1 second (< 2-second minimum).
  const auto samples = make_pulse_signal(30, fps, 1.2);
  EXPECT_FALSE(algo.compute(samples, fps).has_value());
}

TEST(ChromAlgorithmTest, ConstantSignalReturnsNullopt) {
  ChromAlgorithm algo;
  const double fps = 30.0;
  // A perfectly constant signal has zero stddev in Y → nullopt.
  const std::vector<RgbSample> samples(90, {100.0, 80.0, 60.0});
  EXPECT_FALSE(algo.compute(samples, fps).has_value());
}

TEST(ChromAlgorithmTest, NearZeroMeanReturnsNullopt) {
  ChromAlgorithm algo;
  const double fps = 30.0;
  // RGB values below 1.0 trigger the near-zero guard.
  const std::vector<RgbSample> samples(90, {0.1, 0.1, 0.1});
  EXPECT_FALSE(algo.compute(samples, fps).has_value());
}

// ---------------------------------------------------------------------------
// Normal operation — BPM expected in valid range
// ---------------------------------------------------------------------------

TEST(ChromAlgorithmTest, SyntheticPulseSignalInValidRange) {
  ChromAlgorithm algo;
  const double fps = 30.0;
  const int N = 300;            // 10 seconds
  const double pulse_hz = 1.2;  // 72 BPM

  const auto samples = make_pulse_signal(N, fps, pulse_hz);
  const auto result = algo.compute(samples, fps);

  ASSERT_TRUE(result.has_value());
  // Accept ±5 BPM tolerance (one frequency bin at 30 fps / 300 samples = 6 BPM).
  EXPECT_NEAR(*result, 72.0, 6.0);
}

TEST(ChromAlgorithmTest, HighHeartRateInValidRange) {
  ChromAlgorithm algo;
  const double fps = 30.0;
  const int N = 300;
  const double pulse_hz = 2.5;  // 150 BPM

  const auto samples = make_pulse_signal(N, fps, pulse_hz);
  const auto result = algo.compute(samples, fps);

  ASSERT_TRUE(result.has_value());
  EXPECT_GE(*result, 42.0);
  EXPECT_LE(*result, 240.0);
}

TEST(ChromAlgorithmTest, ResultIsWithinPhysiologicalBounds) {
  ChromAlgorithm algo;
  const double fps = 30.0;
  const int N = 300;

  for (double pulse_hz : {0.8, 1.0, 1.5, 2.0, 3.0}) {
    const auto samples = make_pulse_signal(N, fps, pulse_hz);
    const auto result = algo.compute(samples, fps);
    if (result.has_value()) {
      EXPECT_GE(*result, 42.0)  << "pulse_hz=" << pulse_hz;
      EXPECT_LE(*result, 240.0) << "pulse_hz=" << pulse_hz;
    }
  }
}

// ---------------------------------------------------------------------------
// Algorithm metadata
// ---------------------------------------------------------------------------

TEST(ChromAlgorithmTest, NameIsChrom) {
  ChromAlgorithm algo;
  EXPECT_EQ(algo.name(), "CHROM");
}

}  // namespace
}  // namespace heartbeat
