#ifndef HEARTBEAT_SIGNAL_RGB_SAMPLE_H_
#define HEARTBEAT_SIGNAL_RGB_SAMPLE_H_

namespace heartbeat {

// A single frame's mean RGB values extracted from a skin-tone ROI.
// Uses plain doubles with no platform-specific dependencies so that
// algorithm implementations can remain pure C++/std.
struct RgbSample {
  double r = 0.0;
  double g = 0.0;
  double b = 0.0;
};

}  // namespace heartbeat

#endif  // HEARTBEAT_SIGNAL_RGB_SAMPLE_H_
