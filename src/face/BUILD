package(default_visibility = ["//heartbeat:__subpackages__"])

cc_library(
    name = "face",
    srcs = ["face_landmark_detector.cc"],
    hdrs = ["face_landmark_detector.h"],
    deps = [
        "//mediapipe/framework/formats:image",
        "//mediapipe/framework/formats:image_frame",
        "//mediapipe/framework/formats:image_frame_opencv",
        "//mediapipe/framework/port:opencv_core",
        "//mediapipe/framework/port:opencv_imgproc",
        "//mediapipe/tasks/cc/vision/face_landmarker",
        "@com_google_absl//absl/status:statusor",
    ],
)
