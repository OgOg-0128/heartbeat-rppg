# アーキテクチャ

> English version → [architecture.md](architecture.md)

## システム全体像

2つの実行モードがあり、どちらも同じ顔検出・rPPGパイプラインを共有します。

### パターン1 — デスクトップアプリ（Linux/X11）

```mermaid
graph TD
    subgraph ホスト
        CAM_DEV["/dev/video0\nカメラデバイス"]
        X11["X11ディスプレイ"]
    end

    subgraph Dockerコンテナ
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

    CAM_DEV -->|BGRフレーム| CAMERA
    CAMERA -->|cv::Mat| FLD
    FLD -->|FaceLandmarkerResult| pipeline
    pipeline -->|BPM + ROI| RENDERER
    FLD -->|FaceLandmarkerResult| RENDERER
    RENDERER -->|imshow / X11| X11
```

### パターン3 — Webアプリ（OS問わず）

```mermaid
graph TD
    subgraph ブラウザ
        CAM_JS["getUserMedia\nカメラキャプチャ"]
        CANVAS["Canvas\nオーバーレイ描画"]
        JS["app.js\nWebSocketクライアント"]
    end

    subgraph Dockerコンテナ ["Dockerコンテナ — ポート8080"]
        subgraph heartbeat_web["heartbeat_web (main_web.cc)"]
            HTTP["HttpServer\nBoost.Beast"]
            subgraph ws_session["WebSocketSession（タブごと）"]
                FLD2["FaceLandmarkDetector"]
                subgraph pipeline2["RppgPipeline"]
                    CHROM2["ChromAlgorithm"]
                    ROI2["CheekRoiExtractor"]
                    BUF2["SignalBuffer"]
                end
            end
        end
    end

    CAM_JS -->|JPEGバイナリ| JS
    JS -->|WebSocketバイナリ| HTTP
    HTTP --> ws_session
    ws_session -->|JSONレスポンス| HTTP
    HTTP -->|WebSocketテキスト| JS
    JS --> CANVAS
```

---

## メインループ（`main.cc`）

```mermaid
flowchart TD
    START([開始]) --> INIT[初期化\nCamera · Detector · Renderer · RppgPipeline]
    INIT --> CHK_CAM{カメラ\n開けた?}
    CHK_CAM -- No --> FAIL([終了 FAILURE])
    CHK_CAM -- Yes --> LOOP{g_running?}
    LOOP -- No --> DONE([終了 SUCCESS])
    LOOP -- Yes --> READ[camera.read frame]
    READ -- 失敗 --> LOOP
    READ -- 成功 --> TS[timestamp_ms を計算\n経過時間から]
    TS --> DETECT[detector.detect\nframe, timestamp_ms]
    DETECT -- 成功 --> UPDATE[rppg_pipeline.update\nframe, result]
    UPDATE --> DRAWLM[renderer.draw_landmarks]
    DRAWLM --> DRAWBPM[renderer.draw_bpm\nbpm, rois]
    DETECT -- 失敗 --> DRAWBPM2[renderer.draw_bpm\nnullopt, 空]
    DRAWBPM --> SHOW[renderer.show frame]
    DRAWBPM2 --> SHOW
    SHOW --> QUIT{should_quit?}
    QUIT -- Yes --> DONE
    QUIT -- No --> LOOP
```

---

## WebSocketプロトコル

Webアプリは `ws://host:8080/ws` のWebSocket接続1本で通信します。

### クライアント → サーバー

`getUserMedia` でキャプチャしたJPEGエンコード画像を最大15fpsでバイナリフレームとして送信します。
クライアントはリクエスト/レスポンス方式（サーバーの返答を待ってから次フレームを送信）を採用し、バックプレッシャーを防ぎます。

### サーバー → クライアント

以下のフィールドを持つJSONオブジェクトをテキストフレームで返します。

| フィールド | 型 | 説明 |
|-----------|-----|------|
| `bpm` | `number` | 現在のBPM推定値（計測中は `0`） |
| `measuring` | `bool` | 信号が十分に蓄積するまで `true` |
| `landmarks` | `Array<{x,y}>` | 468個の正規化顔ランドマーク座標 |
| `rois` | `Array<{x,y,w,h}>` | 頬ROI矩形（0〜1に正規化） |
| `waveform` | `number[]` | DC除去済み緑チャンネル波形 |
| `spectrum` | `number[]` | 片側パワースペクトル（\|DFT\|²） |
| `spectrum_n` | `number` | スペクトル計算に使ったサンプル数（Hz軸の計算に必要） |

---

## モジュール詳細

### `heartbeat::Camera`

**ファイル:** `src/camera/camera.h`, `camera.cc`

`cv::VideoCapture` をラップしてV4L2デバイスを管理し、BGRフレームを取得します。

| メソッド | 戻り値 | 説明 |
|----------|--------|------|
| `Camera(device_id, width, height)` | — | デバイスを開き解像度を設定 |
| `read(frame)` | `bool` | 次フレームを取得 |
| `is_opened()` | `bool` | デバイスのオープン状態 |
| `fps()` | `double` | カメラFPS（`CAP_PROP_FPS`） |
| `release()` | `void` | デバイスを解放 |

---

### `heartbeat::FaceLandmarkDetector`

**ファイル:** `src/face/face_landmark_detector.h`, `face_landmark_detector.cc`

MediaPipe Face Landmarkerタスクを `VIDEO` モードでラップします。BGRフレームをRGBに変換してから推論を実行します。

| メソッド | 戻り値 | 説明 |
|----------|--------|------|
| `Create(model_path, use_gpu)` | `StatusOr<unique_ptr<…>>` | ファクトリ — 検出器を初期化 |
| `detect(frame, timestamp_ms)` | `StatusOr<FaceLandmarkerResult>` | 1フレームのランドマーク検出 |

> `timestamp_ms` はコール間で単調増加する必要があります（テンポラルフィルタリングのため）。

---

### `heartbeat::IRppgAlgorithm`

**ファイル:** `src/rppg/i_rppg_algorithm.h`

rPPGアルゴリズムの戦略インターフェース（Strategy パターン）。実装は pure C++（OpenCV/MediaPipe 非依存）であるため、Docker なしでユニットテストが可能です。

| メソッド | 戻り値 | 説明 |
|----------|--------|------|
| `compute(samples, fps)` | `optional<double>` | バッファのスナップショットからBPMを推定；信頼性不足のときは nullopt |
| `min_samples(fps)` | `int` | compute() を呼び出すために必要な最小サンプル数 |
| `name()` | `string` | アルゴリズム識別名 |

---

### `heartbeat::ChromAlgorithm`

**ファイル:** `src/rppg/chrom_algorithm.h`, `chrom_algorithm.cc`

CHROM rPPGアルゴリズム（de Haan & Jeanne, 2013）の実装。pure C++、OpenCV/MediaPipe 依存なし。

| メソッド | 戻り値 | 説明 |
|----------|--------|------|
| `compute(samples, fps)` | `optional<double>` | BPMを返す；縮退信号やサンプル不足の場合は nullopt |
| `min_samples(fps)` | `int` | `fps × 2`（2秒分のデータ） |
| `name()` | `string` | `"CHROM"` |

---

### `heartbeat::CheekRoiExtractor`

**ファイル:** `src/rppg/cheek_roi_extractor.h`, `cheek_roi_extractor.cc`

MediaPipe 顔ランドマーク結果から左右の頬バウンディングボックスを計算します（OpenCV/MediaPipe 依存）。

| メソッド | 戻り値 | 説明 |
|----------|--------|------|
| `compute(result, width, height)` | `vector<cv::Rect>` | 左右の頬ROIを返す |

---

### `heartbeat::RppgPipeline`

**ファイル:** `src/rppg/rppg_pipeline.h`, `rppg_pipeline.cc`

rPPG処理パイプライン全体を統括します。`IRppgAlgorithm` を依存性注入で受け取るため、アルゴリズムの差し替えが容易です。

| メソッド | 戻り値 | 説明 |
|----------|--------|------|
| `RppgPipeline(algorithm, fps, buffer_seconds)` | — | アルゴリズムの所有権を受け取る |
| `update(frame, result)` | `vector<cv::Rect>` | 1フレームを処理し、頬ROIリストを返す |
| `bpm()` | `optional<double>` | 現在の推定BPM（不足時は nullopt） |
| `algorithm_name()` | `string` | アクティブなアルゴリズム名 |
| `waveform()` | `vector<double>` | DC除去・Hanning窓適用済みの緑チャンネル波形（表示用） |
| `spectrum()` | `vector<double>` | 片側パワースペクトル（\|DFT\|²）（表示用） |
| `spectrum_n()` | `int` | 最後のスペクトル計算に使ったサンプル数 |
| `reset()` | `void` | バッファとBPMをクリア |

**内部パラメータ：**

| フィールド | 値 | 目的 |
|-----------|-----|------|
| `buffer_` | fps × 10 秒 | RGB信号の循環バッファ（`SignalBuffer`） |
| `compute_interval_` | fps × 0.25 | BPM再計算の間隔（フレーム数） |

---

### `heartbeat::SignalBuffer`

**ファイル:** `src/signal/signal_buffer.h`, `signal_buffer.cc`

最新 N 件の `RgbSample` を保持する循環バッファ。pure C++。

| メソッド | 戻り値 | 説明 |
|----------|--------|------|
| `SignalBuffer(max_size)` | — | バッファを確保 |
| `push(sample)` | `void` | サンプルを追加；満杯なら最古を破棄 |
| `snapshot()` | `vector<RgbSample>` | 最古→最新の順でコピーを返す |
| `size()` | `int` | 現在のサンプル数 |
| `clear()` | `void` | バッファをリセット |

---

### `heartbeat::HttpServer`

**ファイル:** `src/server/http_server.h`, `http_server.cc`

Boost.BeastによるAsync HTTP + WebSocketサーバー。`web_root/` から静的ファイルを配信し、`/ws` パスのリクエストをWebSocketにアップグレードします。

| クラス | 役割 |
|--------|------|
| `Listener` | TCP接続を受け付け、`HttpSession` にディスパッチ |
| `HttpSession` | 静的ファイル配信（GET）またはWebSocketへのアップグレード |
| `WebSocketSession` | タブごとに生成。`FaceLandmarkDetector` + `RppgPipeline` を所有し、JPEGデコード→rPPG処理→JSONレスポンスを実行 |

| 設定フィールド | デフォルト | 説明 |
|---|---|---|
| `host` | `"0.0.0.0"` | バインドアドレス |
| `port` | `8080` | リッスンポート |
| `web_root` | `"web"` | 静的ファイルディレクトリ |
| `model_path` | `"models/face_landmarker.task"` | MediaPipeモデルパス |
| `fps` | `15.0` | クライアントのフレームレート目標値 |
| `buffer_seconds` | `10.0` | rPPG信号バッファ長（秒） |
| `thread_count` | `2` | io_contextスレッドプールサイズ |

---

### `heartbeat::Renderer`

**ファイル:** `src/renderer/renderer.h`, `renderer.cc`

オーバーレイ描画とOpenCVウィンドウ管理を担当します。

| メソッド | 戻り値 | 説明 |
|----------|--------|------|
| `draw_landmarks(frame, result)` | `void` | 468点のドットと輪郭線を描画 |
| `draw_bpm(frame, bpm, rois)` | `void` | ROI矩形とBPMテキストを描画 |
| `draw_waveform(frame, waveform)` | `void` | 左下にオシロスコープ風波形を描画 |
| `draw_spectrum(frame, spectrum, fps, n)` | `void` | 右下にパワースペクトル棒グラフを描画 |
| `show(frame)` | `void` | `imshow` + `waitKey(1)` |
| `should_quit()` | `bool` | ESCまたは'q'が押されたらtrue |

**描画する輪郭接続：**

| 部位 | 接続数 | 色（BGR） |
|------|--------|---------|
| 顔の輪郭（Face Oval） | 36 | `(200,200,200)` 灰 |
| 左目 | 16 | `(0,255,255)` 水色 |
| 右目 | 16 | `(0,255,255)` 水色 |
| 唇 | 20 | `(0,0,255)` 赤 |

---

## クラス図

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

    ICamera      <|.. Camera : 実装
    IRppgAlgorithm <|.. ChromAlgorithm : 実装
    IRenderer    <|.. Renderer : 実装

    RppgPipeline o-- IRppgAlgorithm : 所有
    RppgPipeline o-- SignalBuffer : 所有
    RppgPipeline o-- CheekRoiExtractor : 所有
    RppgPipeline ..> FaceLandmarkDetector : 結果型を使用

    main ..> ICamera : 使用
    main ..> FaceLandmarkDetector : 使用
    main ..> RppgPipeline : 使用
    main ..> IRenderer : 使用
```

---

## データフロー

```mermaid
flowchart LR
    CAM[/"カメラ\nBGR cv::Mat"/] --> BGR2RGB["BGR → RGB\ncv::cvtColor"]
    BGR2RGB --> MP["MediaPipe\nDetectForVideo"]
    MP --> |"FaceLandmarkerResult\n468個の正規化ランドマーク"| RPPG["RppgPipeline"]
    RPPG --> |"頬ROI\ncv::Rect × 2"| REN["Renderer"]
    RPPG --> |"optional BPM\ndouble"| REN
    RPPG --> |"waveform\nvector~double~"| REN
    RPPG --> |"spectrum / spectrum_n\nvector~double~ / int"| REN
    MP --> |"FaceLandmarkerResult"| REN
    REN --> |"オーバーレイ済みフレーム\ncv::imshow"| WIN[/"GUIウィンドウ"/]
```

---

## Bazelターゲット構成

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

    subgraph pure_cpp["pure C++ — Docker なしでテスト可能"]
        IALGO
        CHROM_T
        DFT
        BP
        SIGBUF
        RGB
    end
```

---

## Docker構成

### デスクトップアプリ（`dev` サービス）

```mermaid
graph TD
    subgraph ホストファイルシステム
        SRC["./src"]
        SCRIPTS["./scripts"]
        CAMDEV["/dev/video0"]
        XSOCK["/tmp/.X11-unix"]
    end

    subgraph Dockerボリューム
        BCACHE["bazel-cache\n/root/.cache/bazel"]
    end

    subgraph コンテナ /opt/mediapipe
        SYMLINK["heartbeat ⟶ /app/src"]
        MODELS["models/\nface_landmarker.task"]
        BINARY["bazel-bin/heartbeat/\nheartbeat_app"]
    end

    SRC      -. "ボリュームマウント" .-> SYMLINK
    SCRIPTS  -. "ボリュームマウント" .-> SCRIPTS2["/app/scripts"]
    CAMDEV   -. "デバイス"           .-> CAMDEV
    XSOCK    -. "X11ソケット"        .-> XSOCK
    BCACHE   -. "ボリューム"         .-> BCACHE
    SYMLINK --> BINARY
```

### Webアプリ（`web` サービス）

```mermaid
graph TD
    subgraph ホストファイルシステム
        SRC2["./src"]
        WEB2["./web"]
        SCRIPTS2["./scripts"]
    end

    subgraph Dockerボリューム
        BCACHE2["bazel-cache\n/root/.cache/bazel"]
    end

    subgraph コンテナ /opt/mediapipe
        SYMLINK2["heartbeat ⟶ /app/src"]
        WEBSYM["web ⟶ /app/web"]
        MODELS2["models/\nface_landmarker.task"]
        BINARY2["bazel-bin/heartbeat/\nheartbeat_web\n:8080"]
    end

    HOST["ホストのブラウザ\nlocalhost:8080"]

    SRC2     -. "ボリュームマウント" .-> SYMLINK2
    WEB2     -. "ボリュームマウント" .-> WEBSYM
    SCRIPTS2 -. "ボリュームマウント" .-> SCRIPTS3["/app/scripts"]
    BCACHE2  -. "ボリューム"         .-> BCACHE2
    SYMLINK2 --> BINARY2
    WEBSYM --> BINARY2
    HOST <-->|"HTTP / WebSocket\nポート8080"| BINARY2
```
