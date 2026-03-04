package(default_visibility = ["//visibility:private"])

# All test targets depend only on pure C++ libraries (no OpenCV/MediaPipe),
# so they can be run without a camera, display, or Docker container.

cc_test(
    name = "dft_utils_test",
    srcs = ["dft_utils_test.cc"],
    deps = [
        "//heartbeat/signal:dft_utils",
        "@com_google_googletest//:gtest_main",
    ],
)

cc_test(
    name = "signal_buffer_test",
    srcs = ["signal_buffer_test.cc"],
    deps = [
        "//heartbeat/signal:signal_buffer",
        "@com_google_googletest//:gtest_main",
    ],
)

cc_test(
    name = "chrom_algorithm_test",
    srcs = ["chrom_algorithm_test.cc"],
    deps = [
        "//heartbeat/rppg:chrom_algorithm",
        "@com_google_googletest//:gtest_main",
    ],
)
