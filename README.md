# Heartbeat

[![Unit Tests](https://github.com/OgOg/heartbeat/actions/workflows/test.yml/badge.svg)](https://github.com/OgOg/heartbeat/actions/workflows/test.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)

A real-time, contactless heart rate estimation application that analyses subtle skin-color changes in a webcam stream using **rPPG (remote Photoplethysmography)**.

```mermaid
graph LR
    CAM[📷 Camera] --> APP[heartbeat_app]
    APP --> WIN[🖥️ GUI Window\nBPM overlay]
```

> Japanese documentation → [README_JP.md](README_JP.md)

## Features

- **Contactless BPM measurement** — no wearable sensor required
- **Real-time display** — landmark overlay, cheek ROIs, and BPM text at camera frame rate
- **CHROM algorithm** — chrominance-based rPPG (de Haan & Jeanne, 2013), robust to illumination variation
- **CPU and GPU modes** — switchable via command-line flag
- **Docker-based** — reproducible build environment with Bazel cache persistence

## Requirements

| Item | Requirement |
|------|-------------|
| OS | Linux with X11 display |
| Docker | Engine 20.10+ |
| Docker Compose | v2.0+ |
| Camera | V4L2 device (e.g. `/dev/video0`) |
| Display | X11-compatible desktop environment |

## Quick Start

```bash
# 1. Clone the repository
git clone <repository-url>
cd heartbeat

# 2. Allow Docker to connect to the X11 server
xhost +local:docker

# 3. Build and run (first run takes 30–60 minutes to compile MediaPipe)
docker compose run --rm dev /app/scripts/run.sh
```

Press **ESC** or **q** in the window to quit.

## Usage

### Run (build + execute)

```bash
# CPU mode (default)
docker compose run --rm dev /app/scripts/run.sh

# GPU mode
docker compose run --rm dev /app/scripts/run_gpu.sh
```

### Build only

```bash
docker compose run --rm dev /app/scripts/build.sh      # CPU
docker compose run --rm dev /app/scripts/build_gpu.sh  # GPU
```

### Interactive shell

```bash
docker compose run --rm dev bash
# inside the container:
/app/scripts/run.sh
```

### Custom flags

Run Bazel directly inside the container to override default parameters:

```bash
bazel run -c opt --define MEDIAPIPE_DISABLE_GPU=1 //heartbeat:heartbeat_app -- \
    --device_id=0   \
    --width=1280    \
    --height=720    \
    --model_path=/opt/mediapipe/models/face_landmarker.task
```

### CLI flags

| Flag | Type | Default | Description |
|------|------|---------|-------------|
| `--device_id` | `int` | `0` | Camera device number (`N` in `/dev/videoN`) |
| `--width` | `int` | `640` | Capture width (px) |
| `--height` | `int` | `480` | Capture height (px) |
| `--model_path` | `string` | `models/face_landmarker.task` | Path to the Face Landmarker model |
| `--use_gpu` | `bool` | `false` | Enable GPU delegate for inference |

> `run.sh` / `run_gpu.sh` default to `--width=3840 --height=2160` (4 K).
> When the camera does not support 4 K the driver automatically selects the nearest supported resolution.

## Documentation

| Document | Content |
|----------|---------|
| [Specification](docs/specification.md) | Functional requirements, CHROM algorithm, parameter spec |
| [Architecture](docs/architecture.md) | Module design, class diagram, data flow |
| [Development Guide](docs/development.md) | Build instructions, project layout, coding conventions |

## Troubleshooting

**Camera fails to open**
```
Failed to open camera (device_id=0)
```
- Verify the device exists: `ls /dev/video*`
- Ensure no other application holds the camera.
- Check the `devices` entry in `docker-compose.yml`.

**Window does not appear**
```
error: cannot connect to X server
```
- Check `echo $DISPLAY` (typically `:0`).
- Run `xhost +local:docker` before starting the container.

**"Measuring..." persists**
- Keep your face clearly visible to the camera.
- Improve room lighting (low light degrades accuracy).
- The first BPM value appears after approximately **2 seconds** of data accumulation.

## License

The application source code is released under the MIT License.
Third-party libraries retain their own licenses:

- [MediaPipe](https://github.com/google-ai-edge/mediapipe) — Apache 2.0
- [OpenCV](https://opencv.org/) — Apache 2.0
- [Abseil-C++](https://abseil.io/) — Apache 2.0

## Reference

de Haan, G., & Jeanne, V. (2013). *Robust Pulse Rate From Chrominance-Based rPPG*. IEEE Transactions on Biomedical Engineering, **60**(10), 2878–2886.
