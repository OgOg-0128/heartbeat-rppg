# Architecture

> Japanese version → [architecture_JP.md](architecture_JP.md)

## System Overview

Two run modes are available. Both share the same face detection and rPPG pipeline.

### Pattern 1 — Desktop App (Linux/X11)

```mermaid
graph TD
    subgraph Host
        CAM_DEV["/dev/video0\nCamera device"]
        X11["X11 Display"]
    end

    subgraph Docker Container
        subgraph heartbeat_app["heartbeat_app (main.cc)"]
            CAMERA["Camera\ncamera.h"]
            FLD["FaceLandmarkDetector\nface_landmark_detector.h"]
            subgraph pipeline["RppgPipeline\nrppg_pipeline.h"]
                CHROM["ChromAlgorithm\nchrom_algorithm.h"]
                ROI["CheekRoiExtractor\ncheek_roi_extractor.h"]
                BUF["SignalBuffer\nsignal_buffer.h"]
            end
            RENDERER["Renderer\nrenderer.h"]
        end
    end

    CAM_DEV -->|BGR frames| CAMERA
    CAMERA -->|cv::Mat| FLD
    FLD -->|FaceLandmarkerResult| pipeline
    pipeline -->|BPM + ROIs| RENDERER
    FLD -->|FaceLandmarkerResult| RENDERER
    RENDERER -->|imshow / X11| X11
```

### Pattern 3 — Web App (any OS)

```mermaid
graph TD
    subgraph Browser
        CAM_JS["getUserMedia\ncamera capture"]
        CANVAS["Canvas\noverlay rendering"]
        JS["app.js\nWebSocket client"]
    end

    subgraph Docker Container ["Docker Container — port 8080"]
        subgraph heartbeat_web["heartbeat_web (main_web.cc)"]
            HTTP["HttpServer\nBoost.Beast"]
            subgraph ws_session["WebSocketSession (per tab)"]
                FLD2["FaceLandmarkDetector"]
                subgraph pipeline2["RppgPipeline"]
                    CHROM2["ChromAlgorithm"]
                    ROI2["CheekRoiExtractor"]
                    BUF2["SignalBuffer"]
                end
            end
        end
    end

    CAM_JS -->|JPEG binary| JS
    JS -->|WebSocket binary| HTTP
    HTTP --> ws_session
    ws_session -->|JSON response| HTTP
    HTTP -->|WebSocket text| JS
    JS --> CANVAS
```

---

## Main Loop (`main.cc`)

```mermaid
flowchart TD
    START([Start]) --> INIT[Initialize\nCamera · Detector · Renderer · RppgPipeline]
    INIT --> CHK_CAM{Camera\nopened?}
    CHK_CAM -- No --> FAIL([Exit FAILURE])
    CHK_CAM -- Yes --> LOOP{g_running?}
    LOOP -- No --> DONE([Exit SUCCESS])
    LOOP -- Yes --> READ[camera.read frame]
    READ -- fail --> LOOP
    READ -- ok --> TS[Compute timestamp_ms\nfrom elapsed wall time]
    TS --> DETECT[detector.detect\nframe, timestamp_ms]
    DETECT -- ok --> UPDATE[rppg_pipeline.update\nframe, result]
    UPDATE --> DRAWLM[renderer.draw_landmarks]
    DRAWLM --> DRAWBPM[renderer.draw_bpm\nbpm, rois]
    DETECT -- fail --> DRAWBPM2[renderer.draw_bpm\nnullopt, empty]
    DRAWBPM --> SHOW[renderer.show frame]
    DRAWBPM2 --> SHOW
    SHOW --> QUIT{should_quit?}
    QUIT -- Yes --> DONE
    QUIT -- No --> LOOP
```

---

## WebSocket Protocol

The web app communicates via a single WebSocket connection at `ws://host:8080/ws`.

### Client → Server

Binary frames containing a JPEG-encoded image captured from `getUserMedia` at up to 15 fps.
The client uses a request/response pattern — it waits for the server reply before sending the next frame, preventing backpressure.

### Server → Client

Text frames containing a JSON object:

| Field | Type | Description |
|-------|------|-------------|
| `bpm` | `number` | Current BPM estimate (`0` while measuring) |
| `measuring` | `bool` | `true` until enough signal is accumulated |
| `landmarks` | `Array<{x,y}>` | 468 normalized face landmark positions |
| `rois` | `Array<{x,y,w,h}>` | Cheek ROI rectangles (normalized 0–1) |
| `waveform` | `number[]` | DC-removed green-channel waveform |
| `spectrum` | `number[]` | One-sided power spectrum (|DFT|²) |
| `spectrum_n` | `number` | Sample count used for spectrum (for Hz axis) |

---

## Module Descriptions

### `heartbeat::Camera`

**Files:** `src/camera/camera.h`, `camera.cc`

Wraps `cv::VideoCapture` to open a V4L2 device and read BGR frames.

| Method | Returns | Description |
|--------|---------|-------------|
| `Camera(device_id, width, height)` | — | Opens device and sets resolution |
| `read(frame)` | `bool` | Grabs the next frame |
| `is_opened()` | `bool` | Device open status |
| `fps()` | `double` | Camera FPS (`CAP_PROP_FPS`) |
| `release()` | `void` | Closes the device |

---

### `heartbeat::FaceLandmarkDetector`

**Files:** `src/face/face_landmark_detector.h`, `face_landmark_detector.cc`

Wraps the MediaPipe Face Landmarker task in `VIDEO` mode, converting BGR frames to RGB before inference.

| Method | Returns | Description |
|--------|---------|-------------|
| `Create(model_path, use_gpu)` | `StatusOr<unique_ptr<…>>` | Factory — initializes the landmarker |
| `detect(frame, timestamp_ms)` | `StatusOr<FaceLandmarkerResult>` | Detects landmarks in one frame |

> `timestamp_ms` must increase monotonically to enable temporal filtering.

---

### `heartbeat::IRppgAlgorithm`

**File:** `src/rppg/i_rppg_algorithm.h`

Strategy interface for rPPG algorithms. Implementations must be pure C++ (no OpenCV/MediaPipe dependency), enabling unit testing without Docker.

| Method | Returns | Description |
|--------|---------|-------------|
| `compute(samples, fps)` | `optional<double>` | Estimates BPM from buffer snapshot; nullopt if unreliable |
| `min_samples(fps)` | `int` | Minimum samples required before compute() is called |
| `name()` | `string` | Human-readable algorithm identifier |

---

### `heartbeat::ChromAlgorithm`

**Files:** `src/rppg/chrom_algorithm.h`, `chrom_algorithm.cc`

Implements the CHROM rPPG algorithm (de Haan & Jeanne, 2013). Pure C++ — no OpenCV/MediaPipe dependency.

| Method | Returns | Description |
|--------|---------|-------------|
| `compute(samples, fps)` | `optional<double>` | Returns BPM or nullopt (degenerate signal, too few samples) |
| `min_samples(fps)` | `int` | `fps × 2` (2 seconds of data) |
| `name()` | `string` | `"CHROM"` |

---

### `heartbeat::CheekRoiExtractor`

**Files:** `src/rppg/cheek_roi_extractor.h`, `cheek_roi_extractor.cc`

Derives two cheek bounding boxes from MediaPipe face landmark results (OpenCV/MediaPipe dependent).

| Method | Returns | Description |
|--------|---------|-------------|
| `compute(result, width, height)` | `vector<cv::Rect>` | Returns left and right cheek ROIs |

---

### `heartbeat::RppgPipeline`

**Files:** `src/rppg/rppg_pipeline.h`, `rppg_pipeline.cc`

Orchestrates the full rPPG processing pipeline. Accepts any `IRppgAlgorithm` via dependency injection.

| Method | Returns | Description |
|--------|---------|-------------|
| `RppgPipeline(algorithm, fps, buffer_seconds)` | — | Transfers ownership of the algorithm |
| `update(frame, result)` | `vector<cv::Rect>` | Processes one frame; returns cheek ROIs |
| `bpm()` | `optional<double>` | Current BPM estimate (nullopt if buffer insufficient) |
| `algorithm_name()` | `string` | Name of the active algorithm |
| `waveform()` | `vector<double>` | DC-removed, Hanning-windowed green-channel waveform for display |
| `spectrum()` | `vector<double>` | One-sided power spectrum (|DFT|²) for display |
| `spectrum_n()` | `int` | Number of waveform samples used for the last spectrum computation |
| `reset()` | `void` | Clears buffer and BPM |

**Internal parameters:**

| Field | Value | Purpose |
|-------|-------|---------|
| `buffer_` | fps × 10 s | Circular RGB signal buffer (`SignalBuffer`) |
| `compute_interval_` | fps × 0.25 | BPM recomputation frequency (frames) |

---

### `heartbeat::SignalBuffer`

**Files:** `src/signal/signal_buffer.h`, `signal_buffer.cc`

Thread-safe circular buffer that retains the most recent N `RgbSample` values. Pure C++.

| Method | Returns | Description |
|--------|---------|-------------|
| `SignalBuffer(max_size)` | — | Allocates buffer for `max_size` samples |
| `push(sample)` | `void` | Appends a sample; evicts oldest when full |
| `snapshot()` | `vector<RgbSample>` | Returns oldest-to-newest copy |
| `size()` | `int` | Current number of samples |
| `clear()` | `void` | Resets the buffer |

---

### `heartbeat::HttpServer`

**Files:** `src/server/http_server.h`, `http_server.cc`

Async HTTP + WebSocket server built on Boost.Beast. Serves static files from `web_root/` and upgrades `/ws` paths to WebSocket.

| Class | Role |
|-------|------|
| `Listener` | Accepts TCP connections and dispatches to `HttpSession` |
| `HttpSession` | Serves static files (GET) or upgrades to WebSocket |
| `WebSocketSession` | One per browser tab — owns `FaceLandmarkDetector` + `RppgPipeline`; decodes JPEG, runs rPPG, replies with JSON |

| Config field | Default | Description |
|---|---|---|
| `host` | `"0.0.0.0"` | Bind address |
| `port` | `8080` | Listen port |
| `web_root` | `"web"` | Static file directory |
| `model_path` | `"models/face_landmarker.task"` | MediaPipe model |
| `fps` | `15.0` | Expected client frame rate |
| `buffer_seconds` | `10.0` | rPPG signal buffer length |
| `thread_count` | `2` | io_context thread pool size |

---

### `heartbeat::Renderer`

**Files:** `src/renderer/renderer.h`, `renderer.cc`

Draws annotated overlays on frames and manages the OpenCV window.

| Method | Returns | Description |
|--------|---------|-------------|
| `draw_landmarks(frame, result)` | `void` | Draws 468 dots and contour lines |
| `draw_bpm(frame, bpm, rois)` | `void` | Draws ROI rectangles and BPM text |
| `draw_waveform(frame, waveform)` | `void` | Draws oscilloscope-style waveform at bottom-left |
| `draw_spectrum(frame, spectrum, fps, n)` | `void` | Draws power spectrum bar chart at bottom-right |
| `show(frame)` | `void` | `imshow` + `waitKey(1)` |
| `should_quit()` | `bool` | True if ESC or 'q' was pressed |

**Contour connections drawn:**

| Part | Count | Color (BGR) |
|------|-------|-------------|
| Face oval | 36 | `(200,200,200)` grey |
| Left eye | 16 | `(0,255,255)` cyan |
| Right eye | 16 | `(0,255,255)` cyan |
| Lips | 20 | `(0,0,255)` red |

---

## Class Diagram

```mermaid
classDiagram
    class ICamera {
        <<interface>>
        +read(frame) bool
        +is_opened() bool
        +fps() double
        +release() void
    }

    class Camera {
        -VideoCapture cap_
        +Camera(device_id, width, height)
        +read(frame) bool
        +is_opened() bool
        +fps() double
        +release() void
    }

    class FaceLandmarkDetector {
        -FaceLandmarker landmarker_
        +Create(model_path, use_gpu) StatusOr
        +detect(frame, timestamp_ms) StatusOr
    }

    class IRppgAlgorithm {
        <<interface>>
        +compute(samples, fps) optional~double~
        +min_samples(fps) int
        +name() string
    }

    class ChromAlgorithm {
        +compute(samples, fps) optional~double~
        +min_samples(fps) int
        +name() string
    }

    class CheekRoiExtractor {
        +compute(result, width, height) vector~Rect~
    }

    class SignalBuffer {
        -int max_size_
        -deque~RgbSample~ buf_
        +SignalBuffer(max_size)
        +push(sample) void
        +snapshot() vector~RgbSample~
        +size() int
        +clear() void
    }

    class RppgPipeline {
        -unique_ptr~IRppgAlgorithm~ algorithm_
        -double fps_
        -SignalBuffer buffer_
        -CheekRoiExtractor roi_extractor_
        -int compute_interval_
        -optional~double~ current_bpm_
        +RppgPipeline(algorithm, fps, buffer_seconds)
        +update(frame, result) vector~Rect~
        +bpm() optional~double~
        +algorithm_name() string
        +waveform() vector~double~
        +spectrum() vector~double~
        +spectrum_n() int
        +reset() void
    }

    class IRenderer {
        <<interface>>
        +draw_landmarks(frame, result) void
        +draw_bpm(frame, bpm, rois) void
        +draw_waveform(frame, waveform) void
        +draw_spectrum(frame, spectrum, fps, n) void
        +show(frame) void
        +should_quit() bool
    }

    class Renderer {
        -string window_name_
        -int last_key_
        +draw_landmarks(frame, result) void
        +draw_bpm(frame, bpm, rois) void
        +draw_waveform(frame, waveform) void
        +draw_spectrum(frame, spectrum, fps, n) void
        +show(frame) void
        +should_quit() bool
    }

    ICamera      <|.. Camera : implements
    IRppgAlgorithm <|.. ChromAlgorithm : implements
    IRenderer    <|.. Renderer : implements

    RppgPipeline o-- IRppgAlgorithm : owns
    RppgPipeline o-- SignalBuffer : owns
    RppgPipeline o-- CheekRoiExtractor : owns
    RppgPipeline ..> FaceLandmarkDetector : uses result type

    main ..> ICamera : uses
    main ..> FaceLandmarkDetector : uses
    main ..> RppgPipeline : uses
    main ..> IRenderer : uses
```

---

## Data Flow

```mermaid
flowchart LR
    CAM[/"Camera\nBGR cv::Mat"/] --> BGR2RGB["BGR → RGB\ncv::cvtColor"]
    BGR2RGB --> MP["MediaPipe\nDetectForVideo"]
    MP --> |"FaceLandmarkerResult\n468 normalized landmarks"| RPPG["RppgPipeline"]
    RPPG --> |"cheek ROIs\ncv::Rect × 2"| REN["Renderer"]
    RPPG --> |"optional BPM\ndouble"| REN
    RPPG --> |"waveform\nvector~double~"| REN
    RPPG --> |"spectrum / spectrum_n\nvector~double~ / int"| REN
    MP --> |"FaceLandmarkerResult"| REN
    REN --> |"annotated frame\ncv::imshow"| WIN[/"GUI Window"/]
```

---

## Bazel Target Graph

```mermaid
graph TD
    APP["//heartbeat:heartbeat_app\nmain.cc"]
    WEB["//heartbeat:heartbeat_web\nmain_web.cc"]

    APP --> CAM["//heartbeat/camera"]
    APP --> FACE["//heartbeat/face"]
    APP --> REN["//heartbeat/renderer"]
    APP --> PIPE["//heartbeat/rppg:rppg_pipeline"]
    APP --> CHROM_T["//heartbeat/rppg:chrom_algorithm"]
    APP --> ABSL["@com_google_absl\nflags · log"]

    WEB --> SRV["//heartbeat/server:http_server"]
    WEB --> ABSL
    SRV --> FACE
    SRV --> PIPE
    SRV --> CHROM_T
    SRV --> BEAST["@boost//:beast"]
    SRV --> JSON["@nlohmann_json//:json"]

    PIPE --> ROI_T["//heartbeat/rppg:cheek_roi_extractor"]
    PIPE --> IALGO["//heartbeat/rppg:i_rppg_algorithm"]
    PIPE --> SIGBUF["//heartbeat/signal:signal_buffer"]
    PIPE --> FACE

    CHROM_T --> IALGO
    CHROM_T --> DFT["//heartbeat/signal:dft_utils"]
    CHROM_T --> BP["//heartbeat/signal:bandpass_filter"]

    IALGO --> RGB["//heartbeat/signal:rgb_sample"]
    SIGBUF --> RGB
    DFT --> RGB

    ROI_T --> FACE
    ROI_T --> OCV1["opencv_core\nopencv_imgproc"]

    FACE --> MPTASK["mediapipe/tasks\nface_landmarker"]
    FACE --> MPFMT["mediapipe/framework\nformats:image*"]
    FACE --> ABSL2["absl/status:statusor"]

    REN --> OCV2["opencv_highgui\nopencv_imgproc"]
    CAM --> OCV3["opencv_video"]

    subgraph pure_cpp["Pure C++ — testable without Docker"]
        IALGO
        CHROM_T
        DFT
        BP
        SIGBUF
        RGB
    end
```

---

## Docker Architecture

### Desktop App (`dev` service)

```mermaid
graph TD
    subgraph Host filesystem
        SRC["./src"]
        SCRIPTS["./scripts"]
        CAMDEV["/dev/video0"]
        XSOCK["/tmp/.X11-unix"]
    end

    subgraph Docker Volume
        BCACHE["bazel-cache\n/root/.cache/bazel"]
    end

    subgraph Container /opt/mediapipe
        SYMLINK["heartbeat ⟶ /app/src"]
        MODELS["models/\nface_landmarker.task"]
        BINARY["bazel-bin/heartbeat/\nheartbeat_app"]
    end

    SRC      -. "volume mount" .-> SYMLINK
    SCRIPTS  -. "volume mount" .-> SCRIPTS2["/app/scripts"]
    CAMDEV   -. "device"       .-> CAMDEV
    XSOCK    -. "X11 socket"   .-> XSOCK
    BCACHE   -. "volume"       .-> BCACHE
    SYMLINK --> BINARY
```

### Web App (`web` service)

```mermaid
graph TD
    subgraph Host filesystem
        SRC2["./src"]
        WEB2["./web"]
        SCRIPTS2["./scripts"]
    end

    subgraph Docker Volume
        BCACHE2["bazel-cache\n/root/.cache/bazel"]
    end

    subgraph Container /opt/mediapipe
        SYMLINK2["heartbeat ⟶ /app/src"]
        WEBSYM["web ⟶ /app/web"]
        MODELS2["models/\nface_landmarker.task"]
        BINARY2["bazel-bin/heartbeat/\nheartbeat_web\n:8080"]
    end

    HOST["Host Browser\nlocalhost:8080"]

    SRC2     -. "volume mount" .-> SYMLINK2
    WEB2     -. "volume mount" .-> WEBSYM
    SCRIPTS2 -. "volume mount" .-> SCRIPTS3["/app/scripts"]
    BCACHE2  -. "volume"       .-> BCACHE2
    SYMLINK2 --> BINARY2
    WEBSYM --> BINARY2
    HOST <-->|"HTTP / WebSocket\nport 8080"| BINARY2
```
