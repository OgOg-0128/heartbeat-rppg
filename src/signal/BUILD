package(default_visibility = ["//heartbeat:__subpackages__"])

# Shared data type: RgbSample. Header-only, no platform dependencies.
cc_library(
    name = "rgb_sample",
    hdrs = ["rgb_sample.h"],
)

# DFT utilities: power spectrum and sample standard deviation.
# Pure C++ — no OpenCV or MediaPipe dependencies.
cc_library(
    name = "dft_utils",
    srcs = ["dft_utils.cc"],
    hdrs = ["dft_utils.h"],
)

# Zero-phase Butterworth bandpass filter (filtfilt).
# Pure C++ — no OpenCV or MediaPipe dependencies.
cc_library(
    name = "bandpass_filter",
    srcs = ["bandpass_filter.cc"],
    hdrs = ["bandpass_filter.h"],
)

# Circular RGB signal buffer.
# Pure C++ — no OpenCV or MediaPipe dependencies.
cc_library(
    name = "signal_buffer",
    srcs = ["signal_buffer.cc"],
    hdrs = ["signal_buffer.h"],
    deps = [":rgb_sample"],
)
