# Heartbeat

[![Unit Tests](https://github.com/OgOg/heartbeat/actions/workflows/test.yml/badge.svg)](https://github.com/OgOg/heartbeat/actions/workflows/test.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)

A real-time, contactless heart rate estimation application that analyses subtle skin-color changes in a webcam stream using **rPPG (remote Photoplethysmography)**.

```mermaid
graph LR
    subgraph "Pattern 1 — Desktop (Linux)"
        CAM[📷 V4L2 Camera] --> APP[heartbeat_app]
        APP --> WIN[🖥️ X11 Window]
    end

    subgraph "Pattern 3 — Web App (any OS)"
        BR[🌐 Browser] -->|JPEG frames via WebSocket| SRV[heartbeat_web]
        SRV -->|JSON BPM + landmarks| BR
    end
```

> Japanese documentation → [README_JP.md](README_JP.md)

## Features

- **Contactless BPM measurement** — no wearable sensor required
- **Real-time display** — landmark overlay, cheek ROIs, waveform and spectrum
- **CHROM algorithm** — chrominance-based rPPG (de Haan & Jeanne, 2013), robust to illumination variation
- **Two run modes** — desktop app (Linux/X11) and cross-platform web app (any OS + browser)
- **Docker-based** — reproducible build environment with Bazel cache persistence

## Requirements

### Web App mode (Pattern 3) — recommended for macOS / Windows

| Item | Requirement |
|------|-------------|
| OS | Any (macOS, Linux, Windows) |
| Docker | Engine 20.10+ with Docker Compose v2.0+ |
| Browser | Chrome, Firefox, Safari, Edge (WebRTC required) |

### Desktop App mode (Pattern 1) — Linux only

| Item | Requirement |
|------|-------------|
| OS | Linux with X11 display |
| Docker | Engine 20.10+ |
| Docker Compose | v2.0+ |
| Camera | V4L2 device (e.g. `/dev/video0`) |
| Display | X11-compatible desktop environment |

## Quick Start

### Web App (any OS)

```bash
# 1. Clone the repository
git clone <repository-url>
cd heartbeat

# 2. Start the web server (first run takes 20–40 minutes to compile)
docker compose up web

# 3. Open your browser
open http://localhost:8080   # macOS
# or navigate to http://localhost:8080 on any OS

# 4. Click "Start", allow camera access → BPM appears after ~10 seconds
```

### Desktop App (Linux only)

```bash
# 1. Allow Docker to connect to the X11 server
xhost +local:docker

# 2. Build and run (first run takes 30–60 minutes to compile MediaPipe)
docker compose run --rm dev /app/scripts/run.sh
```

Press **ESC** or **q** in the window to quit.

## Usage

### Web App (`heartbeat_web`)

```bash
# Start (build on first run, then serve)
docker compose up web

# Stop
docker compose down web
```

Open **http://localhost:8080**, click **Start**, and allow camera access.
BPM is displayed after approximately 10 seconds of data accumulation.

#### Web app CLI flags

| Flag | Type | Default | Description |
|------|------|---------|-------------|
| `--port` | `uint16` | `8080` | HTTP/WebSocket port |
| `--web_root` | `string` | `web` | Static file directory |
| `--model_path` | `string` | `models/face_landmarker.task` | Face Landmarker model path |
| `--threads` | `int` | `2` | IO thread count |

### Desktop App (`heartbeat_app`)

```bash
# CPU mode (default)
docker compose run --rm dev /app/scripts/run.sh

# GPU mode
docker compose run --rm dev /app/scripts/run_gpu.sh
```

#### Desktop app CLI flags

| Flag | Type | Default | Description |
|------|------|---------|-------------|
| `--device_id` | `int` | `0` | Camera device number (`N` in `/dev/videoN`) |
| `--width` | `int` | `640` | Capture width (px) |
| `--height` | `int` | `480` | Capture height (px) |
| `--model_path` | `string` | `models/face_landmarker.task` | Path to the Face Landmarker model |
| `--use_gpu` | `bool` | `false` | Enable GPU delegate for inference |

> `run.sh` / `run_gpu.sh` default to `--width=3840 --height=2160` (4K).
> When the camera does not support 4K the driver automatically selects the nearest supported resolution.

## Documentation

| Document | Content |
|----------|---------|
| [Specification](docs/specification.md) | Functional requirements, CHROM algorithm, parameter spec |
| [Architecture](docs/architecture.md) | Module design, class diagram, data flow |
| [Development Guide](docs/development.md) | Build instructions, project layout, coding conventions |

## Troubleshooting

**Browser cannot connect to `localhost:8080`**
- Verify the container is running: `docker compose ps`
- If stopped, restart with `docker compose up web`.

**Camera permission denied in browser**
- Click the camera icon in the address bar and allow access.
- On macOS, grant camera permission to your browser in System Settings → Privacy & Security → Camera.

**"Measuring..." persists in the web app**
- Keep your face clearly visible and well-lit.
- BPM requires approximately **10 seconds** of stable signal before the first estimate appears.

**Camera fails to open (desktop app)**
```
Failed to open camera (device_id=0)
```
- Verify the device exists: `ls /dev/video*`
- Ensure no other application holds the camera.
- Check the `devices` entry in `docker-compose.yml`.

**Window does not appear (desktop app)**
```
error: cannot connect to X server
```
- Check `echo $DISPLAY` (typically `:0`).
- Run `xhost +local:docker` before starting the container.

## License

The application source code is released under the MIT License.
Third-party libraries retain their own licenses:

- [MediaPipe](https://github.com/google-ai-edge/mediapipe) — Apache 2.0
- [OpenCV](https://opencv.org/) — Apache 2.0
- [Abseil-C++](https://abseil.io/) — Apache 2.0
- [Boost.Beast](https://www.boost.org/doc/libs/release/libs/beast/) — BSL-1.0
- [nlohmann/json](https://github.com/nlohmann/json) — MIT

## Reference

de Haan, G., & Jeanne, V. (2013). *Robust Pulse Rate From Chrominance-Based rPPG*. IEEE Transactions on Biomedical Engineering, **60**(10), 2878–2886.
