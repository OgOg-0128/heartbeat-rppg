#include "heartbeat/rppg/rppg_pipeline.h"

#include <algorithm>
#include <cmath>

#include "heartbeat/signal/bandpass_filter.h"
#include "heartbeat/signal/dft_utils.h"
#include "mediapipe/framework/port/opencv_imgproc_inc.h"

namespace heartbeat {

RppgPipeline::RppgPipeline(std::unique_ptr<IRppgAlgorithm> algorithm,
                             double fps,
                             double buffer_seconds)
    : algorithm_(std::move(algorithm)),
      fps_(fps),
      buffer_(static_cast<int>(fps * buffer_seconds)),
      compute_interval_(std::max(1, static_cast<int>(fps * 0.25))) {}

std::vector<cv::Rect> RppgPipeline::update(const cv::Mat& frame,
                                             const FaceLandmarkerResult& result) {
  const std::vector<cv::Rect> rois =
      roi_extractor_.compute(result, frame.cols, frame.rows);
  if (rois.empty()) return {};

  // Average the mean RGB across all valid cheek ROIs for a more stable signal.
  buffer_.push(extract_mean_rgb(frame, rois));

  // Recompute BPM and power spectrum at the configured interval.
  ++frame_count_;
  if (buffer_.size() >= algorithm_->min_samples(fps_) &&
      frame_count_ % compute_interval_ == 0) {
    current_bpm_ = algorithm_->compute(buffer_.snapshot(), fps_);
  }
  if (frame_count_ % compute_interval_ == 0 && !last_waveform_.empty()) {
    // Zero-pad to fps*60 samples so each DFT bin spans exactly 1 BPM (1/60 Hz).
    const int padded_n = static_cast<int>(fps_ * 60.0);
    std::vector<double> padded = last_waveform_;
    if (padded_n > static_cast<int>(padded.size())) {
      padded.resize(padded_n, 0.0);
    }
    last_spectrum_ = dft::power_spectrum(padded);
    last_spectrum_n_ = padded_n;
  }

  // Update the display waveform: DC removal → bandpass → Hanning window.
  {
    const auto samples = buffer_.snapshot();
    const int N = static_cast<int>(samples.size());
    if (N >= 2) {
      double mean_g = 0.0;
      for (const auto& s : samples) mean_g += s.g;
      mean_g /= N;
      if (mean_g > 1.0) {
        std::vector<double> g_dc(N);
        for (int i = 0; i < N; ++i) g_dc[i] = samples[i].g / mean_g - 1.0;

        const auto g_filt = bandpass::filter(g_dc, fps_, 0.0, 3.0);

        std::vector<double> wave(N);
        for (int i = 0; i < N; ++i) {
          const double hann =
              0.5 * (1.0 - std::cos(2.0 * M_PI * i / (N - 1)));
          wave[i] = g_filt[i] * hann;
        }
        last_waveform_ = std::move(wave);
      }
    }
  }

  return rois;
}

std::string RppgPipeline::algorithm_name() const {
  return algorithm_ ? algorithm_->name() : "(none)";
}

void RppgPipeline::reset() {
  buffer_.clear();
  current_bpm_ = std::nullopt;
  frame_count_ = 0;
}

RgbSample RppgPipeline::extract_mean_rgb(
    const cv::Mat& frame, const std::vector<cv::Rect>& rois) const {
  double sum_r = 0.0, sum_g = 0.0, sum_b = 0.0;
  for (const auto& roi : rois) {
    // cv::mean() returns channel means in [B, G, R, A] order for BGR images.
    const cv::Scalar mean_val = cv::mean(frame(roi));
    sum_b += mean_val[0];
    sum_g += mean_val[1];
    sum_r += mean_val[2];
  }
  const double n = static_cast<double>(rois.size());
  return {sum_r / n, sum_g / n, sum_b / n};
}

}  // namespace heartbeat
