#!/bin/bash
set -e

cd /opt/mediapipe

# Create symlink for heartbeat source (entrypoint does this too, but just in case)
if [ ! -e "heartbeat" ] && [ -d "/app/src" ]; then
    ln -sf /app/src heartbeat
fi

echo "=== Building heartbeat_app (CPU) ==="
bazel build -c opt \
    --define MEDIAPIPE_DISABLE_GPU=1 \
    //heartbeat:heartbeat_app

echo ""
echo "Build successful!"
echo "Binary: bazel-bin/heartbeat/heartbeat_app"
