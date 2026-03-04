#ifndef HEARTBEAT_FACE_FACE_LANDMARK_DETECTOR_H_
#define HEARTBEAT_FACE_FACE_LANDMARK_DETECTOR_H_

#include <memory>
#include <string>
#include <vector>

#include "absl/status/statusor.h"
#include "mediapipe/framework/port/opencv_core_inc.h"
#include "mediapipe/tasks/cc/vision/face_landmarker/face_landmarker.h"

namespace heartbeat {

// Type alias for the MediaPipe Face Landmarker result.
// face_landmarks contains one entry per detected face, each holding
// 468 normalized 3-D landmark positions in the range [0, 1].
using FaceLandmarkerResult =
    mediapipe::tasks::vision::face_landmarker::FaceLandmarkerResult;

// FaceLandmarkDetector wraps the MediaPipe Face Landmarker task.
// It runs in VIDEO mode, detecting up to one face per frame and returning
// 468 normalized landmarks. Callers must supply monotonically increasing
// timestamps (milliseconds) on each detect() call.
class FaceLandmarkDetector {
 public:
  // Factory method — creates and returns an initialized detector.
  //   model_path : path to the face_landmarker.task model file
  //   use_gpu    : if true, enables the GPU delegate for inference
  static absl::StatusOr<std::unique_ptr<FaceLandmarkDetector>> Create(
      const std::string& model_path, bool use_gpu = false);

  // Detects face landmarks in |frame| (BGR format).
  // |timestamp_ms| must increase monotonically across successive calls.
  absl::StatusOr<FaceLandmarkerResult> detect(const cv::Mat& frame,
                                               int64_t timestamp_ms);

 private:
  FaceLandmarkDetector() = default;
  std::unique_ptr<mediapipe::tasks::vision::face_landmarker::FaceLandmarker>
      landmarker_;
};

}  // namespace heartbeat

#endif  // HEARTBEAT_FACE_FACE_LANDMARK_DETECTOR_H_
