#include "heartbeat/rppg/cheek_roi_extractor.h"

#include <algorithm>
#include <cmath>

namespace heartbeat {

std::vector<cv::Rect> CheekRoiExtractor::compute(
    const FaceLandmarkerResult& result,
    int frame_width, int frame_height) const {
  if (result.face_landmarks.empty()) return {};

  const auto& landmarks = result.face_landmarks[0].landmarks;
  // At least 362 landmarks are needed to access the right-cheek indices.
  if (static_cast<int>(landmarks.size()) < 362) return {};

  return compute_from_landmarks(landmarks, frame_width, frame_height);
}

std::vector<cv::Rect> CheekRoiExtractor::compute_from_landmarks(
    const std::vector<Landmark>& landmarks,
    int frame_width, int frame_height) const {
  // Landmark indices for each cheek (MediaPipe 468-point face mesh):
  //   Left cheek  (right side from camera's perspective):
  //     outer eye corner = 33,  inner eye corner = 133,  mouth corner = 61
  //   Right cheek (left side from camera's perspective):
  //     outer eye corner = 263, inner eye corner = 362,  mouth corner = 291

  const float w = static_cast<float>(frame_width);
  const float h = static_cast<float>(frame_height);

  // --- Left cheek center --------------------------------------------------
  const float le_x = (landmarks[33].x + landmarks[133].x) / 2.0f * w;
  const float le_y = (landmarks[33].y + landmarks[133].y) / 2.0f * h;
  const float lm_x = landmarks[61].x * w;
  const float lm_y = landmarks[61].y * h;
  const float lc_x = (le_x + lm_x) / 2.0f;
  const float lc_y = (le_y + lm_y) / 2.0f;

  // --- Right cheek center -------------------------------------------------
  const float re_x = (landmarks[263].x + landmarks[362].x) / 2.0f * w;
  const float re_y = (landmarks[263].y + landmarks[362].y) / 2.0f * h;
  const float rm_x = landmarks[291].x * w;
  const float rm_y = landmarks[291].y * h;
  const float rc_x = (re_x + rm_x) / 2.0f;
  const float rc_y = (re_y + rm_y) / 2.0f;

  // ROI half-side: one third of the eye-center-to-mouth-corner distance.
  const float dist = std::hypot(le_x - lm_x, le_y - lm_y);
  const int half = static_cast<int>(dist / 3.0f);
  if (half <= 0) return {};

  std::vector<cv::Rect> rois;
  const cv::Rect left  = make_clipped_rect(lc_x, lc_y, half, frame_width, frame_height);
  const cv::Rect right = make_clipped_rect(rc_x, rc_y, half, frame_width, frame_height);
  if (left.width  > 0 && left.height  > 0) rois.push_back(left);
  if (right.width > 0 && right.height > 0) rois.push_back(right);

  return rois;
}

cv::Rect CheekRoiExtractor::make_clipped_rect(
    float cx, float cy, int half,
    int frame_width, int frame_height) const {
  const int x = std::max(0, static_cast<int>(cx) - half);
  const int y = std::max(0, static_cast<int>(cy) - half);
  const int w = std::min(frame_width  - x, half * 2);
  const int h = std::min(frame_height - y, half * 2);
  return cv::Rect(x, y, w, h);
}

}  // namespace heartbeat
