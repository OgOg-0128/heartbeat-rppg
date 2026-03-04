# Specification

> Japanese version → [specification_JP.md](specification_JP.md)

## Overview

Heartbeat estimates heart rate in real time from an ordinary webcam stream without any contact sensor. It exploits **rPPG (remote Photoplethysmography)**: the subtle, periodic change in skin color caused by blood-volume pulses beneath the skin surface.

The core pipeline is:

```mermaid
flowchart LR
    CAM[Camera\nBGR frame] --> DET[Face Landmark\nDetection]
    DET --> ROI[Cheek ROI\nExtraction]
    ROI --> BUF[RGB Signal\nBuffer]
    BUF --> CHROM[CHROM\nAlgorithm]
    CHROM --> BPM[BPM Estimate]
    BPM --> GUI[GUI Overlay]
```

---

## Functional Requirements

| ID | Feature | Description |
|----|---------|-------------|
| F-01 | Camera capture | Acquire BGR frames from a V4L2 camera device at the device's native frame rate |
| F-02 | Face landmark detection | Detect 468 3-D facial landmarks per frame using MediaPipe Face Landmarker |
| F-03 | Cheek ROI extraction | Automatically compute left and right cheek regions from landmark positions |
| F-04 | Signal accumulation | Store the mean RGB value of the cheek ROIs in a circular buffer |
| F-05 | BPM estimation | Apply the CHROM algorithm to estimate heart rate from the buffered signal |
| F-06 | Result visualization | Overlay landmarks, ROI rectangles, and the BPM value on the live video frame |
| F-07 | Exit control | Quit the application when the user presses **ESC** or **q** |

## Non-Functional Requirements

| Item | Requirement |
|------|-------------|
| Real-time | Processing must keep up with the camera's frame rate |
| First estimate | BPM value displayed within **2 seconds** of camera start |
| Measurement range | 30–180 BPM (0.5–3.0 Hz) |
| Target accuracy | ±5 BPM in adequate lighting conditions |
| Portability | Must run inside a Docker container on Linux |

---

## System I/O

### Inputs

| Input | Format | Description |
|-------|--------|-------------|
| Camera stream | V4L2 device — BGR frames | Live video source |
| CLI flags | absl::flags format | Runtime configuration |

### Outputs

| Output | Format | Description |
|--------|--------|-------------|
| GUI window | OpenCV `imshow` | Annotated video with BPM overlay |
| Log | absl::log (stderr) | Startup, error, and shutdown messages |

---

## CLI Flags

```
heartbeat_app [flags...]
```

| Flag | Type | Default | Description |
|------|------|---------|-------------|
| `--device_id` | `int` | `0` | V4L2 device number (`N` in `/dev/videoN`) |
| `--width` | `int` | `640` | Requested capture width (px) — driver may clamp |
| `--height` | `int` | `480` | Requested capture height (px) — driver may clamp |
| `--model_path` | `string` | `models/face_landmarker.task` | MediaPipe model file path |
| `--use_gpu` | `bool` | `false` | Enable GPU delegate for landmark inference |

> `run.sh` and `run_gpu.sh` override width/height to **3840 × 2160** (4 K).

---

## Display Specification

### GUI Window — name: `"Heartbeat"`

| Element | Color (BGR) | Description |
|---------|------------|-------------|
| Landmark dots | `(0, 255, 0)` green | All 468 points, radius 1 px |
| Face oval | `(200, 200, 200)` grey | 36 contour connections |
| Eye contours | `(0, 255, 255)` cyan | 16 connections per eye |
| Lip contour | `(0, 0, 255)` red | 20 connections |
| Cheek ROI | `(0, 255, 255)` yellow | 2 px border rectangle |
| BPM text | `(0, 255, 0)` green | `BPM: XX.X`, font scale 1.2, bottom-left |
| Measuring text | `(0, 200, 200)` cyan | `Measuring...` while buffer fills |

---

## Algorithm Specification: CHROM

### Overview

The **CHROM (Chrominance-based rPPG)** algorithm (de Haan & Jeanne, 2013) constructs a chrominance signal from normalized RGB channels to isolate the blood-volume pulse while suppressing specular-reflection noise.

```mermaid
flowchart TD
    F[Video Frame] --> ROI[Compute Cheek ROIs\nfrom landmarks]
    ROI --> RGB[Extract Mean RGB\nper ROI]
    RGB --> BUF[Accumulate in\nCircular Buffer\nfps × 10 s]
    BUF --> RDY{Buffer ≥ fps × 2 s?}
    RDY -- No --> SKIP[Return ROIs\nBPM = nullopt]
    RDY -- Yes --> NORM[Normalize channels\nRn = R / mean_R  etc.]
    NORM --> CHROM[Chrominance signals\nX = 3Rn − 2Gn\nY = 1.5Rn + Gn − 1.5Bn]
    CHROM --> ALPHA[α = std_X / std_Y]
    ALPHA --> SIG[Pulse signal\nS = X − α·Y]
    SIG --> WIN[Hanning window]
    WIN --> DFT[Power spectrum\n|DFT|²]
    DFT --> PEAK[Peak frequency\n0.5 – 3.0 Hz]
    PEAK --> BPM[BPM = peak_freq × 60]
```

### Step 1 — Cheek ROI Calculation

Landmark indices from MediaPipe's 468-point face mesh:

| Cheek | Outer eye corner | Inner eye corner | Mouth corner |
|-------|-----------------|-----------------|--------------|
| Left  | 33              | 133             | 61           |
| Right | 263             | 362             | 291          |

```
eye_center   = midpoint(outer_eye_corner, inner_eye_corner)
cheek_center = midpoint(eye_center, mouth_corner)
half_side    = distance(eye_center, mouth_corner) / 3
```

The resulting square ROI is clipped to the frame boundary.

### Step 2 — Signal Accumulation

| Parameter | Value | Description |
|-----------|-------|-------------|
| Buffer size | `fps × 10 s` | Maximum samples retained |
| Minimum samples | `fps × 2 s` | Threshold before first BPM output |
| Update interval | every `fps × 0.25` frames | BPM recomputation frequency |

### Step 3 — CHROM Signal Generation

```
Rn[i] = R[i] / mean(R)
Gn[i] = G[i] / mean(G)
Bn[i] = B[i] / mean(B)

X[i] = 3·Rn[i] − 2·Gn[i]
Y[i] = 1.5·Rn[i] + Gn[i] − 1.5·Bn[i]

α = std(X) / std(Y)
S[i] = (X[i] − α·Y[i]) · w[i]          # Hanning window w[i]
```

### Step 4 — Spectral Peak Detection

A direct O(N²) DFT is applied to S (N ≤ fps × 10, e.g. 300 samples at 30 fps). The dominant frequency bin within 0.5–3.0 Hz is converted to BPM:

```
df       = fps / N               # frequency resolution (Hz/bin)
k_min    = ceil(0.5 / df)
k_max    = floor(3.0 / df)
peak_k   = argmax(power[k_min .. k_max])
BPM      = peak_k × df × 60
```

---

## Face Landmark Detection Specification

| Parameter | Value |
|-----------|-------|
| Model | MediaPipe Face Landmarker (float16) |
| Landmark count | 468 per face |
| Running mode | `VIDEO` (requires monotonic timestamps) |
| Maximum faces | 1 |
| Face detection confidence | 0.5 |
| Face presence confidence | 0.5 |
| Tracking confidence | 0.5 |
| GPU delegate | Enabled when `--use_gpu=true` |

---

## Camera Specification

| Item | Detail |
|------|--------|
| Backend | OpenCV `cv::VideoCapture` (V4L2) |
| Color format | BGR (OpenCV default) |
| Resolution | Requested via `CAP_PROP_FRAME_WIDTH/HEIGHT`; driver may clamp |
| FPS source | `CAP_PROP_FPS`; falls back to **30 fps** if not reported |

---

## Build System Specification

| Item | Detail |
|------|--------|
| Build tool | Bazel via Bazelisk (auto version selection) |
| Workspace | Integrated into the MediaPipe Bazel workspace |
| Integration | Symlink `/opt/mediapipe/heartbeat` → `/app/src` |
| Optimization | `-c opt` (release build) |
| CPU mode flag | `--define MEDIAPIPE_DISABLE_GPU=1` |
| GPU mode flags | `--copt -DMESA_EGL_NO_X11_HEADERS --copt -DEGL_NO_X11` |
| Model download | Automatic during `docker build` from Google Cloud Storage |
