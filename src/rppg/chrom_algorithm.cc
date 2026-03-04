#include "heartbeat/rppg/chrom_algorithm.h"

#include <algorithm>
#include <cmath>
#include <numeric>

#include "heartbeat/signal/bandpass_filter.h"
#include "heartbeat/signal/dft_utils.h"

namespace heartbeat {

int ChromAlgorithm::min_samples(double fps) const {
  return static_cast<int>(fps * 2.0);
}

std::optional<double> ChromAlgorithm::compute(
    const std::vector<RgbSample>& samples, double fps) const {
  const int N = static_cast<int>(samples.size());
  if (N < min_samples(fps)) return std::nullopt;

  // Unpack interleaved RgbSamples into separate channel vectors.
  std::vector<double> R(N), G(N), B(N);
  for (int i = 0; i < N; ++i) {
    R[i] = samples[i].r;
    G[i] = samples[i].g;
    B[i] = samples[i].b;
  }

  const double mean_R = std::accumulate(R.begin(), R.end(), 0.0) / N;
  const double mean_G = std::accumulate(G.begin(), G.end(), 0.0) / N;
  const double mean_B = std::accumulate(B.begin(), B.end(), 0.0) / N;

  // Guard against near-zero mean (e.g. very dark or fully occluded ROI).
  if (mean_R < 1.0 || mean_G < 1.0 || mean_B < 1.0) return std::nullopt;

  // Step 1 — Normalise channels by their temporal mean, then compute the
  //           CHROM chrominance signals X and Y.
  //   X[i] = 3·Rn[i] − 2·Gn[i]
  //   Y[i] = 1.5·Rn[i] + Gn[i] − 1.5·Bn[i]
  std::vector<double> Xs(N), Ys(N);
  for (int i = 0; i < N; ++i) {
    const double Rn = R[i] / mean_R;
    const double Gn = G[i] / mean_G;
    const double Bn = B[i] / mean_B;
    Xs[i] = 3.0 * Rn - 2.0 * Gn;
    Ys[i] = 1.5 * Rn + Gn - 1.5 * Bn;
  }

  const double std_Xs = dft::stddev(Xs);
  const double std_Ys = dft::stddev(Ys);
  if (std_Ys < 1e-10) return std::nullopt;

  // Step 2 — Build the composite pulse signal S that suppresses specular
  //           reflection noise:  S = X − α·Y,  α = std(X)/std(Y).
  const double alpha = std_Xs / std_Ys;

  // Step 3 — Build S, apply bandpass filter, then Hanning window.
  std::vector<double> S_raw(N);
  for (int i = 0; i < N; ++i) S_raw[i] = Xs[i] - alpha * Ys[i];

  const auto S_filt = bandpass::filter(S_raw, fps, 0.0, 3.0);

  std::vector<double> S(N);
  for (int i = 0; i < N; ++i) {
    const double win = 0.5 * (1.0 - std::cos(2.0 * M_PI * i / (N - 1)));
    S[i] = S_filt[i] * win;
  }

  // Step 4 — Compute the power spectrum and search for the dominant frequency
  //           in the physiologically valid range [0.7, 4.0] Hz (42–240 BPM).
  const std::vector<double> power = dft::power_spectrum(S);

  const double df = fps / static_cast<double>(N);  // frequency resolution (Hz/bin)
  const int k_min = static_cast<int>(std::ceil(0.5 / df));  // 0.5 Hz (30 BPM)
  const int k_max = std::min(static_cast<int>(std::floor(3.0 / df)),
                             static_cast<int>(power.size()) - 1);

  if (k_min > k_max) return std::nullopt;

  int peak_k = k_min;
  for (int k = k_min + 1; k <= k_max; ++k) {
    if (power[k] > power[peak_k]) peak_k = k;
  }

  // Convert the peak frequency bin to BPM.
  return peak_k * df * 60.0;
}

}  // namespace heartbeat
