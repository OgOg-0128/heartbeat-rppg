#ifndef HEARTBEAT_CAMERA_CAMERA_H_
#define HEARTBEAT_CAMERA_CAMERA_H_

#include "mediapipe/framework/port/opencv_video_inc.h"
#include "heartbeat/camera/i_camera.h"

namespace heartbeat {

// Camera is the Linux/OpenCV implementation of ICamera.
// It wraps cv::VideoCapture to access V4L2 camera devices.
// Frames are captured in BGR format (OpenCV default).
// If the device does not support the requested resolution, the driver may
// silently clamp it to the nearest supported size.
class Camera : public ICamera {
 public:
  // Opens the camera device and sets the capture resolution.
  Camera(int device_id = 0, int width = 640, int height = 480);
  ~Camera();

  // Reads the next frame into |frame|. Returns false on failure.
  bool read(cv::Mat& frame);

  // Returns true if the camera device was successfully opened.
  bool is_opened() const;

  // Returns the camera's reported frame rate (CAP_PROP_FPS).
  // Returns 0 when the driver does not expose FPS information.
  double fps() const;

  // Releases the underlying VideoCapture device.
  void release();

 private:
  cv::VideoCapture cap_;
};

}  // namespace heartbeat

#endif  // HEARTBEAT_CAMERA_CAMERA_H_
