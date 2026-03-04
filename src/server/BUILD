cc_library(
    name = "http_server",
    srcs = ["http_server.cc"],
    hdrs = ["http_server.h"],
    visibility = ["//visibility:public"],
    deps = [
        "//heartbeat/face",
        "//heartbeat/rppg:chrom_algorithm",
        "//heartbeat/rppg:rppg_pipeline",
        "//mediapipe/framework/port:opencv_core",
        "//mediapipe/framework/port:opencv_imgcodecs",
        "@com_google_absl//absl/log:absl_log",
        "@boost//:beast",
        "@nlohmann_json//:json",
    ],
    copts = ["-std=c++17"],
    linkopts = ["-lboost_system", "-lpthread"],
)
