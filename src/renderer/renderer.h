#ifndef HEARTBEAT_RENDERER_RENDERER_H_
#define HEARTBEAT_RENDERER_RENDERER_H_

#include <optional>
#include <string>
#include <vector>

#include "mediapipe/framework/port/opencv_core_inc.h"
#include "heartbeat/face/face_landmark_detector.h"
#include "heartbeat/renderer/i_renderer.h"

namespace heartbeat {

// Renderer is the Linux/OpenCV implementation of IRenderer.
// It draws overlays onto cv::Mat frames and shows them via cv::imshow.
class Renderer : public IRenderer {
 public:
  explicit Renderer(const std::string& window_name = "Heartbeat");

  // Draws all 468 face landmarks (dots) and key facial contour connections
  // (face oval, eyes, lips) onto |frame|.
  void draw_landmarks(cv::Mat& frame,
                      const FaceLandmarkerResult& result);

  // Draws cheek ROI rectangles and the BPM value onto |frame|.
  // If |bpm| is std::nullopt, displays "Measuring..." instead.
  void draw_bpm(cv::Mat& frame,
                const std::optional<double>& bpm,
                const std::vector<cv::Rect>& rois);

  // Draws an oscilloscope-style waveform overlay at the bottom-left of |frame|.
  void draw_waveform(cv::Mat& frame, const std::vector<double>& waveform);

  // Draws a power spectrum bar chart at the bottom-right of |frame|.
  void draw_spectrum(cv::Mat& frame, const std::vector<double>& spectrum,
                     double fps, int n);

  // Displays |frame| in the window and polls keyboard input (1 ms wait).
  void show(const cv::Mat& frame);

  // Returns true if the user pressed ESC (27) or 'q'.
  bool should_quit() const;

 private:
  std::string window_name_;
  mutable int last_key_ = -1;
};

}  // namespace heartbeat

#endif  // HEARTBEAT_RENDERER_RENDERER_H_
