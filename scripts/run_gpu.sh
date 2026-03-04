#!/bin/bash
set -e

cd /opt/mediapipe

# Create symlink for heartbeat source
if [ ! -e "heartbeat" ] && [ -d "/app/src" ]; then
    ln -sf /app/src heartbeat
fi

MODEL_PATH="${1:-/opt/mediapipe/models/face_landmarker.task}"

echo "=== Building & Running heartbeat_app (GPU) ==="
echo "Model: ${MODEL_PATH}"
echo ""

bazel run -c opt \
    --copt -DMESA_EGL_NO_X11_HEADERS \
    --copt -DEGL_NO_X11 \
    //heartbeat:heartbeat_app -- \
    --model_path="${MODEL_PATH}" \
    --device_id=0 \
    --width=3840 \
    --height=2160 \
    --use_gpu=true
