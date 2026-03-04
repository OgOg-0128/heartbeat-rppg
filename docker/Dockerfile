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
    && rm -rf /var/lib/apt/lists/*

# Install Bazelisk (auto-selects correct Bazel version for MediaPipe)
RUN wget -qO /usr/local/bin/bazel \
    https://github.com/bazelbuild/bazelisk/releases/latest/download/bazelisk-linux-amd64 \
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

COPY docker/entrypoint.sh /entrypoint.sh
RUN chmod +x /entrypoint.sh

ENTRYPOINT ["/entrypoint.sh"]
CMD ["bash"]
