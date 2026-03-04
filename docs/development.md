# Development Guide

> Japanese version → [development_JP.md](development_JP.md)

## Project Layout

```
heartbeat/
├── README.md                      # Project overview & quick start (EN)
├── README_JP.md                   # Project overview & quick start (JP)
├── docker-compose.yml             # dev / test / web services
├── .gitignore
│
├── docker/
│   ├── Dockerfile                 # Shared container image (arm64 + amd64)
│   └── entrypoint.sh              # Container startup initialization
│
├── docs/
│   ├── specification.md           # Functional spec & algorithm (EN)
│   ├── specification_JP.md        # Functional spec & algorithm (JP)
│   ├── architecture.md            # Module & data-flow design (EN)
│   ├── architecture_JP.md         # Module & data-flow design (JP)
│   ├── development.md             # Developer guide (EN) ← this file
│   └── development_JP.md          # Developer guide (JP)
│
├── models/
│   └── face_landmarker.task       # MediaPipe model (git-ignored)
│
├── scripts/
│   ├── build.sh                   # CPU build (desktop)
│   ├── build_gpu.sh               # GPU build (desktop)
│   ├── run.sh                     # CPU build + run (desktop)
│   ├── run_gpu.sh                 # GPU build + run (desktop)
│   └── run_web.sh                 # Build + run web server
│
├── web/                           # Browser-side assets (web app)
│   ├── index.html                 # Single-page UI
│   └── app.js                     # WebSocket client + Canvas rendering
│
└── src/                           # C++ source (Bazel packages)
    ├── BUILD                      # heartbeat_app + heartbeat_web binary targets
    ├── main.cc                    # Desktop entry point & main loop
    ├── main_web.cc                # Web server entry point
    ├── camera/
    │   ├── BUILD
    │   ├── camera.h
    │   └── camera.cc              # V4L2 camera wrapper
    ├── face/
    │   ├── BUILD
    │   ├── face_landmark_detector.h
    │   └── face_landmark_detector.cc  # MediaPipe Face Landmarker wrapper
    ├── renderer/
    │   ├── BUILD
    │   ├── renderer.h
    │   └── renderer.cc            # OpenCV GUI overlay
    ├── server/
    │   ├── BUILD
    │   ├── http_server.h          # ServerConfig + HttpServer declaration
    │   └── http_server.cc         # Boost.Beast HTTP + WebSocket server
    ├── signal/
    │   ├── BUILD
    │   ├── rgb_sample.h           # Platform-independent RGB data type
    │   ├── dft_utils.h / .cc      # DFT, power spectrum, stddev (pure C++)
    │   ├── bandpass_filter.h / .cc # Zero-phase Butterworth bandpass filter (pure C++)
    │   └── signal_buffer.h / .cc  # Circular RGB buffer (pure C++)
    ├── rppg/
    │   ├── BUILD
    │   ├── i_rppg_algorithm.h     # Strategy interface for rPPG algorithms
    │   ├── chrom_algorithm.h / .cc # CHROM algorithm (pure C++)
    │   ├── cheek_roi_extractor.h / .cc # ROI extraction (OpenCV/MediaPipe)
    │   └── rppg_pipeline.h / .cc  # Orchestration pipeline
    └── tests/
        ├── BUILD
        ├── dft_utils_test.cc
        ├── signal_buffer_test.cc
        └── chrom_algorithm_test.cc
```

---

## Build Instructions

### Prerequisites

- Docker Engine 20.10+
- Docker Compose v2.0+

### Build the Docker image

```bash
docker compose build web   # or: docker compose build dev
```

The image is built automatically on the first `docker compose up` / `docker compose run`.
The same image is shared by all three services (`dev`, `test`, `web`).

### Web App

```bash
# Build + run (first run: 20–40 min)
docker compose up web

# Stop
docker compose down web
```

Open **http://localhost:8080** in a browser.

Output binary (inside the container):
```
/opt/mediapipe/bazel-bin/heartbeat/heartbeat_web
```

### Desktop App (Linux only)

```bash
# CPU mode
docker compose run --rm dev /app/scripts/build.sh    # build only
docker compose run --rm dev /app/scripts/run.sh      # build + run

# GPU mode
docker compose run --rm dev /app/scripts/build_gpu.sh
docker compose run --rm dev /app/scripts/run_gpu.sh
```

Output binary (inside the container):
```
/opt/mediapipe/bazel-bin/heartbeat/heartbeat_app
```

---

## Development Workflow

### Web App

```mermaid
flowchart LR
    EDIT_SRC["Edit src/**\nor web/**"] --> RESTART["docker compose\nrestart web"]
    RESTART --> RELOAD["Reload browser"]
    RELOAD --> EDIT_SRC
```

`./src`, `./web`, and `./scripts` are bind-mounted, so C++ source changes trigger a Bazel recompile on container restart. Browser asset changes (`web/`) are served immediately without restart.

```bash
# Rebuild after C++ changes
docker compose restart web
```

### Desktop App

```mermaid
flowchart LR
    EDIT["Edit source\n./src/**"] --> REBUILD["Rebuild inside\ncontainer"]
    REBUILD --> RUN["Run & verify\nGUI window"]
    RUN --> EDIT
```

```bash
# Open an interactive shell
docker compose run --rm dev bash

# Inside the container — edit-build-run cycle
bazel build -c opt --define MEDIAPIPE_DISABLE_GPU=1 //heartbeat:heartbeat_app
bazel run   -c opt --define MEDIAPIPE_DISABLE_GPU=1 //heartbeat:heartbeat_app -- \
    --device_id=0 --width=1280 --height=720
```

### Bazel cache

The `bazel-cache` Docker volume persists across container restarts.
To force a clean build:

```bash
docker volume rm heartbeat_bazel-cache
```

---

## Adding a New Module

```mermaid
flowchart TD
    A[Create src/mymodule/\nmymodule.h · mymodule.cc] --> B[Write BUILD file]
    B --> C[Add dep to src/BUILD]
    C --> D["#include in main.cc\nor other modules"]
```

### 1. Create source files

```
src/mymodule/
├── BUILD
├── mymodule.h
└── mymodule.cc
```

### 2. Write the BUILD file

```python
package(default_visibility = ["//heartbeat:__subpackages__"])

cc_library(
    name = "mymodule",
    srcs = ["mymodule.cc"],
    hdrs = ["mymodule.h"],
    deps = [
        "//mediapipe/framework/port:opencv_core",
        "@com_google_absl//absl/status:statusor",
    ],
)
```

### 3. Add the dependency to `src/BUILD`

```python
cc_binary(
    name = "heartbeat_app",
    srcs = ["main.cc"],
    deps = [
        "//heartbeat/camera",
        "//heartbeat/face",
        "//heartbeat/mymodule",  # ← add
        "//heartbeat/renderer",
        "//heartbeat/rppg:rppg_pipeline",
        "//heartbeat/rppg:chrom_algorithm",
        ...
    ],
)
```

### 4. Include and use in C++

```cpp
#include "heartbeat/mymodule/mymodule.h"
```

---

## Coding Conventions

This project follows the **Google C++ Style Guide**.

| Item | Convention |
|------|-----------|
| Namespace | `heartbeat::` |
| Class names | `UpperCamelCase` |
| Method names | `snake_case` |
| Member variables | `snake_case_` (trailing underscore) |
| Constants | `kUpperCamelCase` |
| Include guards | `HEARTBEAT_<PATH>_H_` |
| Error handling | `absl::Status` / `absl::StatusOr<T>` |
| Comments | English only |

---

## Key Design Decisions

### MediaPipe workspace integration

MediaPipe ships its own Bazel workspace. Rather than creating a separate workspace, `src/` is symlinked into MediaPipe's workspace as `heartbeat/`. This lets the application reuse all MediaPipe Bazel targets (OpenCV bindings, Abseil, etc.) without additional configuration.

```
/opt/mediapipe/
├── WORKSPACE          ← MediaPipe's Bazel workspace root
└── heartbeat/         ← symlink to /app/src
```

### Direct DFT instead of FFTW

Adding a third-party FFT library to the MediaPipe Bazel workspace requires non-trivial `WORKSPACE` edits. Since the RGB buffer is at most `fps × 10` samples (e.g. 300 at 30 fps), the direct O(N²) DFT in `compute_power_spectrum()` is fast enough and keeps the dependency footprint minimal.

---

## Troubleshooting

### Web app: browser cannot connect to `localhost:8080`

Check the container is running and the port is mapped:

```bash
docker compose ps
docker compose logs web | tail -20
```

If the container exited, check for build errors in the log.

### Web app: camera permission denied

- Click the camera icon in the browser address bar and allow access.
- The page must be served over `http://localhost` or `https://` — camera access is blocked on arbitrary HTTP origins.

### `No such target '//heartbeat:...'`

The workspace symlink may be missing.

```bash
# Check inside the container
ls -la /opt/mediapipe/heartbeat

# Recreate manually
ln -sf /app/src /opt/mediapipe/heartbeat
```

### Stale Bazel cache after a dependency change

```bash
bazel clean --expunge
```

### Face landmarker model not found

```
Failed to create face landmark detector
```

The model is downloaded during `docker build`. Re-download manually if needed:

```bash
# Inside the container
wget -O /opt/mediapipe/models/face_landmarker.task \
  "https://storage.googleapis.com/mediapipe-models/face_landmarker/face_landmarker/float16/latest/face_landmarker.task"
```

### GPU mode on NVIDIA hardware

Add GPU access to `docker-compose.yml`:

```yaml
services:
  dev:
    deploy:
      resources:
        reservations:
          devices:
            - driver: nvidia
              count: 1
              capabilities: [gpu]
```

Then run:

```bash
docker compose run --rm dev /app/scripts/run_gpu.sh
```
