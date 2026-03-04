cc_binary(
    name = "heartbeat_app",
    srcs = ["main.cc"],
    deps = [
        "//heartbeat/camera",
        "//heartbeat/face",
        "//heartbeat/renderer",
        "//heartbeat/rppg:chrom_algorithm",
        "//heartbeat/rppg:rppg_pipeline",
        "@com_google_absl//absl/flags:flag",
        "@com_google_absl//absl/flags:parse",
        "@com_google_absl//absl/log:absl_log",
    ],
)

cc_binary(
    name = "heartbeat_web",
    srcs = ["main_web.cc"],
    deps = [
        "//heartbeat/server:http_server",
        "@com_google_absl//absl/flags:flag",
        "@com_google_absl//absl/flags:parse",
        "@com_google_absl//absl/log:absl_log",
    ],
)
