#ifndef HEARTBEAT_RENDERER_I_RENDERER_H_
#define HEARTBEAT_RENDERER_I_RENDERER_H_

#include <optional>
#include <vector>

#include "mediapipe/framework/port/opencv_core_inc.h"
#include "heartbeat/face/face_landmark_detector.h"

namespace heartbeat {

// IRenderer abstracts the display backend to support platform portability.
//
// The current Linux implementation (Renderer) uses OpenCV imshow.
// Future implementations can target Android SurfaceView, iOS UIKit/Metal, etc.
// A headless (no-op) implementation can be used for automated testing or
// command-line operation without a display.
class IRenderer {
 public:
  virtual ~IRenderer() = default;

  // Draws face landmarks (dots and contour connections) onto |frame|.
  virtual void draw_landmarks(cv::Mat& frame,
                              const FaceLandmarkerResult& result) = 0;

  // Draws cheek ROI rectangles and BPM text (or "Measuring...") onto |frame|.
  virtual void draw_bpm(cv::Mat& frame,
                        const std::optional<double>& bpm,
                        const std::vector<cv::Rect>& rois) = 0;

  // Draws an oscilloscope-style waveform overlay at the bottom-left of |frame|.
  // |waveform| should be DC-removed (values centered near 0). No-op if empty.
  virtual void draw_waveform(cv::Mat& frame,
                             const std::vector<double>& waveform) = 0;

  // Draws a power spectrum bar chart at the bottom-right of |frame|.
  // Shows only the physiological range (0.7–4.0 Hz) with a peak marker.
  // |spectrum| : one-sided power spectrum (size = n/2 + 1)
  // |fps|      : camera frame rate (Hz), used to map bins to Hz
  // |n|        : number of waveform samples used to compute |spectrum|
  virtual void draw_spectrum(cv::Mat& frame,
                             const std::vector<double>& spectrum,
                             double fps, int n) = 0;

  // Displays |frame| and polls for user input.
  virtual void show(const cv::Mat& frame) = 0;

  // Returns true when the user has requested to quit.
  virtual bool should_quit() const = 0;
};

}  // namespace heartbeat

#endif  // HEARTBEAT_RENDERER_I_RENDERER_H_
