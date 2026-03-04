#ifndef HEARTBEAT_RPPG_RPPG_PIPELINE_H_
#define HEARTBEAT_RPPG_RPPG_PIPELINE_H_

#include <memory>
#include <optional>
#include <vector>

#include "mediapipe/framework/port/opencv_core_inc.h"
#include "heartbeat/face/face_landmark_detector.h"
#include "heartbeat/rppg/cheek_roi_extractor.h"
#include "heartbeat/rppg/i_rppg_algorithm.h"
#include "heartbeat/signal/rgb_sample.h"
#include "heartbeat/signal/signal_buffer.h"

namespace heartbeat {

// RppgPipeline orchestrates the full rPPG processing pipeline:
//   1. Extract cheek ROIs from face landmark results (CheekRoiExtractor).
//   2. Compute the mean RGB across all ROIs and accumulate in SignalBuffer.
//   3. Periodically invoke IRppgAlgorithm::compute() to update the BPM.
//
// The algorithm is supplied via dependency injection (constructor parameter),
// making it trivial to swap algorithms for experimentation:
//
//   RppgPipeline pipeline(std::make_unique<ChromAlgorithm>(), fps);
//   // Later: std::make_unique<PosAlgorithm>(), etc.
class RppgPipeline {
 public:
  // algorithm      : rPPG algorithm (ownership transferred)
  // fps            : camera frame rate (Hz) — used for buffer sizing and BPM
  // buffer_seconds : length of the RGB signal buffer retained in memory
  RppgPipeline(std::unique_ptr<IRppgAlgorithm> algorithm,
               double fps,
               double buffer_seconds = 10.0);

  // Processes one video frame.
  // Extracts ROIs, accumulates the RGB sample, and (every compute_interval_
  // frames) recomputes the BPM estimate.
  // Returns the cheek ROI rectangles used this frame (empty if no face found).
  std::vector<cv::Rect> update(const cv::Mat& frame,
                               const FaceLandmarkerResult& result);

  // Current BPM estimate, or std::nullopt when the buffer is insufficient.
  std::optional<double> bpm() const { return current_bpm_; }

  // Name of the active algorithm (for logging/UI display).
  std::string algorithm_name() const;

  // Returns the most recent normalized green-channel waveform, suitable for
  // oscilloscope-style display. DC is removed and a Hanning window is applied
  // to match the pre-processing used inside the rPPG algorithm.
  // Empty until the buffer has accumulated at least 2 samples.
  const std::vector<double>& waveform() const { return last_waveform_; }

  // Returns the one-sided power spectrum (|DFT|²) computed from the most
  // recent waveform, updated every compute_interval_ frames.
  // Empty until the first spectrum computation.
  const std::vector<double>& spectrum() const { return last_spectrum_; }

  // Number of waveform samples used for the most recent spectrum computation.
  // Required by the renderer to convert bin indices to Hz (f = k * fps / n).
  int spectrum_n() const { return last_spectrum_n_; }

  // Clears the signal buffer and resets the BPM estimate.
  void reset();

 private:
  // Computes the mean RGB across all |rois| in |frame| (BGR format assumed).
  RgbSample extract_mean_rgb(const cv::Mat& frame,
                              const std::vector<cv::Rect>& rois) const;

  std::unique_ptr<IRppgAlgorithm> algorithm_;
  double fps_;
  SignalBuffer buffer_;
  CheekRoiExtractor roi_extractor_;

  int frame_count_ = 0;
  int compute_interval_;  // recompute BPM every fps * 0.25 frames

  std::optional<double> current_bpm_;
  std::vector<double> last_waveform_;
  std::vector<double> last_spectrum_;
  int last_spectrum_n_ = 0;
};

}  // namespace heartbeat

#endif  // HEARTBEAT_RPPG_RPPG_PIPELINE_H_
