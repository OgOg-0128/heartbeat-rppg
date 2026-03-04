#ifndef HEARTBEAT_CAMERA_I_CAMERA_H_
#define HEARTBEAT_CAMERA_I_CAMERA_H_

#include "mediapipe/framework/port/opencv_core_inc.h"

namespace heartbeat {

// ICamera abstracts camera device access to support platform portability.
//
// The current Linux implementation (Camera) uses OpenCV VideoCapture / V4L2.
// Future implementations can target Android Camera2, iOS AVFoundation, etc.
// A file-based or synthetic implementation can also be used for testing.
//
// cv::Mat is retained as the frame type because OpenCV itself is
// cross-platform and is already required as a dependency.
class ICamera {
 public:
  virtual ~ICamera() = default;

  // Reads the next frame into |frame| (BGR format). Returns false on failure.
  virtual bool read(cv::Mat& frame) = 0;

  // Returns true if the device was successfully opened.
  virtual bool is_opened() const = 0;

  // Returns the camera's reported frame rate (Hz). May return 0.0 when
  // the driver does not expose FPS information.
  virtual double fps() const = 0;

  // Releases the underlying device resource.
  virtual void release() = 0;
};

}  // namespace heartbeat

#endif  // HEARTBEAT_CAMERA_I_CAMERA_H_
