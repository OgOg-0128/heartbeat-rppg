FROM ubuntu:24.04

ENV DEBIAN_FRONTEND=noninteractive

# System dependencies for MediaPipe and OpenCV
RUN apt-get update && apt-get install -y \
    build-essential \
    git \
    wget \
    curl \
    unzip \
    python3 \
    python3-dev \
    python3-pip \
    python3-numpy \
    cmake \
    pkg-config \
    # OpenCV
    libopencv-core-dev \
    libopencv-highgui-dev \
    libopencv-calib3d-dev \
    libopencv-features2d-dev \
    libopencv-imgproc-dev \
    libopencv-video-dev \
    libopencv-videoio-dev \
    libopencv-imgcodecs-dev \
    libopencv-contrib-dev \
    # Display
    libgl1-mesa-dev \
    libgles2-mesa-dev \
    libegl1-mesa-dev \
    mesa-common-dev \
    libgtk-3-dev \
    # V4L2 for camera
    v4l-utils \
    libv4l-dev \
    # WebSocket server
    libboost-dev \
    libboost-system-dev \
    nlohmann-json3-dev \
    && rm -rf /var/lib/apt/lists/*

# Install Bazelisk (auto-selects correct Bazel version for MediaPipe)
# Architecture-aware: supports both x86_64 (amd64) and aarch64 (arm64).
RUN ARCH=$(uname -m) && \
    case "$ARCH" in \
      x86_64)          BAZEL_ARCH=amd64 ;; \
      aarch64|arm64)   BAZEL_ARCH=arm64 ;; \
      *) echo "Unsupported arch: $ARCH" && exit 1 ;; \
    esac && \
    wget -qO /usr/local/bin/bazel \
      "https://github.com/bazelbuild/bazelisk/releases/latest/download/bazelisk-linux-${BAZEL_ARCH}" \
    && chmod +x /usr/local/bin/bazel

# Clone MediaPipe
RUN git clone --depth 1 https://github.com/google-ai-edge/mediapipe.git /opt/mediapipe

# Enable OpenCV 4.x paths in MediaPipe build config (commented out by default)
RUN sed -i 's|        #"include/|        "include/|g' /opt/mediapipe/third_party/opencv_linux.BUILD

# Download face landmarker model
RUN mkdir -p /opt/mediapipe/models && \
    wget -qO /opt/mediapipe/models/face_landmarker.task \
    "https://storage.googleapis.com/mediapipe-models/face_landmarker/face_landmarker/float16/latest/face_landmarker.task"

WORKDIR /opt/mediapipe

# Fix missing mediapipe/util/analytics package (stub protos)
RUN mkdir -p /opt/mediapipe/mediapipe/util/analytics && \
    printf 'syntax = "proto3";\npackage logs.proto.mediapipe;\n' \
      > /opt/mediapipe/mediapipe/util/analytics/mediapipe_logging_enums.proto && \
    printf 'syntax = "proto3";\npackage logs.proto.mediapipe;\nenum Platform { PLATFORM_UNKNOWN = 0; }\nmessage MediaPipeLogExtension {}\n' \
      > /opt/mediapipe/mediapipe/util/analytics/mediapipe_log_extension.proto && \
    printf 'proto_library(name="mediapipe_logging_enums_proto", srcs=["mediapipe_logging_enums.proto"], visibility=["//visibility:public"])\n\
proto_library(name="mediapipe_log_extension_proto", srcs=["mediapipe_log_extension.proto"], visibility=["//visibility:public"])\n\
cc_proto_library(name="mediapipe_logging_enums_cc_proto", deps=[":mediapipe_logging_enums_proto"], visibility=["//visibility:public"])\n\
cc_proto_library(name="mediapipe_log_extension_cc_proto", deps=[":mediapipe_log_extension_proto"], visibility=["//visibility:public"])\n' \
      > /opt/mediapipe/mediapipe/util/analytics/BUILD && \
    printf '\nnew_local_repository(\n    name = "boost",\n    path = "/usr",\n    build_file_content = """\ncc_library(name = "beast", hdrs = glob(["include/boost/**/*.hpp"]),\n    includes = ["include"], visibility = ["//visibility:public"])\n""",\n)\nnew_local_repository(\n    name = "nlohmann_json",\n    path = "/usr",\n    build_file_content = """\ncc_library(name = "json", hdrs = glob(["include/nlohmann/**/*.hpp"]),\n    includes = ["include"], visibility = ["//visibility:public"])\n""",\n)\n' \
      >> /opt/mediapipe/WORKSPACE

EXPOSE 8080

COPY docker/entrypoint.sh /entrypoint.sh
RUN chmod +x /entrypoint.sh

ENTRYPOINT ["/entrypoint.sh"]
CMD ["bash"]
