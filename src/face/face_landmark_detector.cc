#include "heartbeat/face/face_landmark_detector.h"

#include "mediapipe/framework/formats/image.h"
#include "mediapipe/framework/formats/image_frame.h"
#include "mediapipe/framework/formats/image_frame_opencv.h"
#include "mediapipe/framework/port/opencv_imgproc_inc.h"

namespace heartbeat {

namespace {
namespace vision = mediapipe::tasks::vision;
namespace core = mediapipe::tasks::core;
}  // namespace

absl::StatusOr<std::unique_ptr<FaceLandmarkDetector>>
FaceLandmarkDetector::Create(const std::string& model_path, bool use_gpu) {
  auto options =
      std::make_unique<vision::face_landmarker::FaceLandmarkerOptions>();
  options->base_options.model_asset_path = model_path;

  if (use_gpu) {
    options->base_options.delegate = core::BaseOptions::Delegate::GPU;
  }

  // VIDEO mode requires a monotonically increasing timestamp on each call,
  // which enables temporal filtering for smoother landmark tracking.
  options->running_mode = vision::core::RunningMode::VIDEO;
  options->num_faces = 1;
  options->min_face_detection_confidence = 0.5f;
  options->min_face_presence_confidence = 0.5f;
  options->min_tracking_confidence = 0.5f;

  auto landmarker_or =
      vision::face_landmarker::FaceLandmarker::Create(std::move(options));
  if (!landmarker_or.ok()) {
    return landmarker_or.status();
  }

  auto detector =
      std::unique_ptr<FaceLandmarkDetector>(new FaceLandmarkDetector());
  detector->landmarker_ = std::move(*landmarker_or);
  return detector;
}

absl::StatusOr<FaceLandmarkerResult> FaceLandmarkDetector::detect(
    const cv::Mat& frame, int64_t timestamp_ms) {
  // MediaPipe expects RGB input, but OpenCV provides BGR frames.
  // Create a MediaPipe ImageFrame and convert the color space in-place.
  auto image_frame = std::make_shared<mediapipe::ImageFrame>(
      mediapipe::ImageFormat::SRGB, frame.cols, frame.rows,
      mediapipe::ImageFrame::kDefaultAlignmentBoundary);
  cv::Mat rgb_mat = mediapipe::formats::MatView(image_frame.get());
  cv::cvtColor(frame, rgb_mat, cv::COLOR_BGR2RGB);

  mediapipe::Image mp_image(image_frame);
  return landmarker_->DetectForVideo(mp_image, timestamp_ms);
}

}  // namespace heartbeat
