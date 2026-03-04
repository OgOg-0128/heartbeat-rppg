#!/bin/bash
set -e

cd /opt/mediapipe

# Create symlink for heartbeat source
if [ ! -e "heartbeat" ] && [ -d "/app/src" ]; then
    ln -sf /app/src heartbeat
fi

echo "=== Building heartbeat_app (GPU) ==="
bazel build -c opt \
    --copt -DMESA_EGL_NO_X11_HEADERS \
    --copt -DEGL_NO_X11 \
    //heartbeat:heartbeat_app

echo ""
echo "Build successful! (GPU enabled)"
echo "Binary: bazel-bin/heartbeat/heartbeat_app"
