#include "heartbeat/signal/dft_utils.h"

#include <cmath>
#include <vector>

#include "gtest/gtest.h"

namespace heartbeat {
namespace dft {
namespace {

// ---------------------------------------------------------------------------
// stddev
// ---------------------------------------------------------------------------

TEST(StddevTest, EmptyReturnsZero) {
  EXPECT_DOUBLE_EQ(stddev({}), 0.0);
}

TEST(StddevTest, SingleElementReturnsZero) {
  EXPECT_DOUBLE_EQ(stddev({42.0}), 0.0);
}

TEST(StddevTest, KnownValues) {
  // {1, 3, 5}: n=3, mean=3, sum_sq=(4+0+4)=8, sample variance=8/2=4, std=2.
  EXPECT_NEAR(stddev({1.0, 3.0, 5.0}), 2.0, 1e-9);

  // {0, 2}: n=2, mean=1, sum_sq=(1+1)=2, sample variance=2/1=2, std=sqrt(2).
  EXPECT_NEAR(stddev({0.0, 2.0}), std::sqrt(2.0), 1e-9);
}

TEST(StddevTest, ConstantSignalReturnsNearZero) {
  // A constant signal has zero true variance; floating-point arithmetic may
  // introduce a tiny rounding error, so we use a tolerance rather than
  // exact equality.
  const std::vector<double> v(50, 3.14);
  EXPECT_NEAR(stddev(v), 0.0, 1e-10);
}

// ---------------------------------------------------------------------------
// power_spectrum
// ---------------------------------------------------------------------------

TEST(PowerSpectrumTest, DcSignalPeakAtBinZero) {
  // A constant (DC) signal should have all power at bin 0.
  const int N = 64;
  const std::vector<double> signal(N, 1.0);
  const auto power = power_spectrum(signal);

  ASSERT_EQ(static_cast<int>(power.size()), N / 2 + 1);
  // Bin 0 must have the highest power.
  for (int k = 1; k < static_cast<int>(power.size()); ++k) {
    EXPECT_GT(power[0], power[k]);
  }
}

TEST(PowerSpectrumTest, SineWavePeakAtCorrectBin) {
  // A pure sine wave at a known frequency should produce a peak at the
  // corresponding frequency bin.
  const double fps = 30.0;
  const int N = 300;           // 10 seconds of data
  const double target_hz = 1.2;  // 72 BPM

  std::vector<double> signal(N);
  for (int i = 0; i < N; ++i) {
    signal[i] = std::sin(2.0 * M_PI * target_hz * i / fps);
  }

  const auto power = power_spectrum(signal);
  ASSERT_EQ(static_cast<int>(power.size()), N / 2 + 1);

  // Expected peak bin: round(target_hz * N / fps)
  const int expected_bin = static_cast<int>(std::round(target_hz * N / fps));

  // The expected bin should dominate its immediate neighbours.
  EXPECT_GT(power[expected_bin], power[expected_bin - 1]);
  EXPECT_GT(power[expected_bin], power[expected_bin + 1]);
}

TEST(PowerSpectrumTest, OutputLengthIsHalfPlusOne) {
  for (int N : {10, 64, 100, 300}) {
    const std::vector<double> signal(N, 0.0);
    const auto power = power_spectrum(signal);
    EXPECT_EQ(static_cast<int>(power.size()), N / 2 + 1);
  }
}

}  // namespace
}  // namespace dft
}  // namespace heartbeat
