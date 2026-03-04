package(default_visibility = ["//heartbeat:__subpackages__"])

# --- Algorithm interface (pure C++, no platform dependencies) ---------------

cc_library(
    name = "i_rppg_algorithm",
    hdrs = ["i_rppg_algorithm.h"],
    deps = ["//heartbeat/signal:rgb_sample"],
)

# --- CHROM algorithm implementation (pure C++, no platform dependencies) ----

cc_library(
    name = "chrom_algorithm",
    srcs = ["chrom_algorithm.cc"],
    hdrs = ["chrom_algorithm.h"],
    deps = [
        ":i_rppg_algorithm",
        "//heartbeat/signal:bandpass_filter",
        "//heartbeat/signal:dft_utils",
    ],
)

# --- Cheek ROI extraction (OpenCV + MediaPipe dependency) -------------------

cc_library(
    name = "cheek_roi_extractor",
    srcs = ["cheek_roi_extractor.cc"],
    hdrs = ["cheek_roi_extractor.h"],
    deps = [
        "//heartbeat/face",
        "//mediapipe/framework/port:opencv_core",
    ],
)

# --- Pipeline: ties together ROI extraction, buffer, and algorithm ----------

cc_library(
    name = "rppg_pipeline",
    srcs = ["rppg_pipeline.cc"],
    hdrs = ["rppg_pipeline.h"],
    deps = [
        ":cheek_roi_extractor",
        ":i_rppg_algorithm",
        "//heartbeat/face",
        "//heartbeat/signal:bandpass_filter",
        "//heartbeat/signal:dft_utils",
        "//heartbeat/signal:rgb_sample",
        "//heartbeat/signal:signal_buffer",
        "//mediapipe/framework/port:opencv_core",
        "//mediapipe/framework/port:opencv_imgproc",
    ],
)
