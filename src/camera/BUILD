package(default_visibility = ["//heartbeat:__subpackages__"])

# Platform-agnostic camera interface.
cc_library(
    name = "i_camera",
    hdrs = ["i_camera.h"],
    deps = ["//mediapipe/framework/port:opencv_core"],
)

# Linux/OpenCV implementation of ICamera.
cc_library(
    name = "camera",
    srcs = ["camera.cc"],
    hdrs = ["camera.h"],
    deps = [
        ":i_camera",
        "//mediapipe/framework/port:opencv_video",
    ],
)
