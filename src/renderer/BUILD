package(default_visibility = ["//heartbeat:__subpackages__"])

# Platform-agnostic renderer interface.
cc_library(
    name = "i_renderer",
    hdrs = ["i_renderer.h"],
    deps = [
        "//heartbeat/face",
        "//mediapipe/framework/port:opencv_core",
    ],
)

# Linux/OpenCV implementation of IRenderer.
cc_library(
    name = "renderer",
    srcs = ["renderer.cc"],
    hdrs = ["renderer.h"],
    deps = [
        ":i_renderer",
        "//heartbeat/face",
        "//mediapipe/framework/port:opencv_core",
        "//mediapipe/framework/port:opencv_highgui",
        "//mediapipe/framework/port:opencv_imgproc",
    ],
)
