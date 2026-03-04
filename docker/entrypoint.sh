#!/bin/bash
set -e

# Create symlink for heartbeat source code in MediaPipe workspace
if [ -d "/app/src" ] && [ ! -e "/opt/mediapipe/heartbeat" ]; then
    ln -sf /app/src /opt/mediapipe/heartbeat
fi

# Ensure models are accessible from workspace
if [ ! -e "/opt/mediapipe/heartbeat/models" ]; then
    ln -sf /opt/mediapipe/models /opt/mediapipe/heartbeat/models 2>/dev/null || true
fi

exec "$@"
