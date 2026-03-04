#ifndef HEARTBEAT_RPPG_CHEEK_ROI_EXTRACTOR_H_
#define HEARTBEAT_RPPG_CHEEK_ROI_EXTRACTOR_H_

#include <vector>

#include "mediapipe/framework/port/opencv_core_inc.h"
#include "heartbeat/face/face_landmark_detector.h"

namespace heartbeat {

// CheekRoiExtractor derives left and right cheek Region-of-Interest rectangles
// from MediaPipe's 468-point face mesh landmarks.
//
// Landmark indices used (MediaPipe Face Mesh topology):
//   Left cheek  — outer eye corner: 33,  inner eye corner: 133, mouth: 61
//   Right cheek — outer eye corner: 263, inner eye corner: 362, mouth: 291
//
//   eye_center   = midpoint(outer_corner, inner_corner)
//   cheek_center = midpoint(eye_center, mouth_corner)
//   half_side    = distance(eye_center, mouth_corner) / 3
class CheekRoiExtractor {
 public:
  // Returns up to two cheek ROI rectangles for the first detected face in
  // |result|. Returns an empty vector when no face is detected or when the
  // landmark data is insufficient (fewer than 362 points).
  std::vector<cv::Rect> compute(const FaceLandmarkerResult& result,
                                int frame_width, int frame_height) const;

 private:
  using Landmark =
      mediapipe::tasks::components::containers::NormalizedLandmark;

  // Computes the ROIs from the raw landmark list.
  std::vector<cv::Rect> compute_from_landmarks(
      const std::vector<Landmark>& landmarks,
      int frame_width, int frame_height) const;

  // Returns a square ROI centered at (cx, cy) with the given half-side length,
  // clipped to the frame boundary. Returns an empty Rect when the clipped area
  // has zero width or height.
  cv::Rect make_clipped_rect(float cx, float cy, int half,
                              int frame_width, int frame_height) const;
};

}  // namespace heartbeat

#endif  // HEARTBEAT_RPPG_CHEEK_ROI_EXTRACTOR_H_
