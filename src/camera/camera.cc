#include "heartbeat/camera/camera.h"

namespace heartbeat {

Camera::Camera(int device_id, int width, int height) {
  cap_.open(device_id);
  if (cap_.isOpened()) {
    // Request the desired resolution. The driver may override this with the
    // closest supported size, so the actual resolution may differ.
    cap_.set(cv::CAP_PROP_FRAME_WIDTH, width);
    cap_.set(cv::CAP_PROP_FRAME_HEIGHT, height);
  }
}

Camera::~Camera() { release(); }

bool Camera::read(cv::Mat& frame) { return cap_.read(frame); }

bool Camera::is_opened() const { return cap_.isOpened(); }

double Camera::fps() const { return cap_.get(cv::CAP_PROP_FPS); }

void Camera::release() {
  if (cap_.isOpened()) {
    cap_.release();
  }
}

}  // namespace heartbeat
