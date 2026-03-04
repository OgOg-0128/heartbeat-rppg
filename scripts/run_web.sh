#!/bin/bash
set -e
cd /opt/mediapipe

[ ! -e heartbeat ] && ln -sf /app/src heartbeat
[ ! -e web ] && ln -sf /app/web web

bazel run -c opt --define MEDIAPIPE_DISABLE_GPU=1 \
    --jobs=2 --local_ram_resources=5120 \
    //heartbeat:heartbeat_web -- \
    --model_path=/opt/mediapipe/models/face_landmarker.task \
    --port=8080 \
    --web_root=/app/web
