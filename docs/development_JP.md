# 開発者ガイド

> English version → [development.md](development.md)

## ディレクトリ構成

```
heartbeat/
├── README.md                      # プロジェクト概要・クイックスタート（英語）
├── README_JP.md                   # プロジェクト概要・クイックスタート（日本語）
├── docker-compose.yml
├── .gitignore
│
├── docker/
│   ├── Dockerfile                 # 開発コンテナ定義
│   └── entrypoint.sh              # コンテナ起動時の初期化スクリプト
│
├── docs/
│   ├── specification.md           # 機能仕様・アルゴリズム（英語）
│   ├── specification_JP.md        # 機能仕様・アルゴリズム（日本語）
│   ├── architecture.md            # モジュール設計・データフロー（英語）
│   ├── architecture_JP.md         # モジュール設計・データフロー（日本語）
│   ├── development.md             # 開発者ガイド（英語）
│   └── development_JP.md          # 開発者ガイド（日本語） ← 本ファイル
│
├── models/
│   └── face_landmarker.task       # MediaPipeモデル（.gitignore対象）
│
├── scripts/
│   ├── build.sh                   # CPUビルド
│   ├── build_gpu.sh               # GPUビルド
│   ├── run.sh                     # CPUビルド＆実行
│   └── run_gpu.sh                 # GPUビルド＆実行
│
└── src/                           # C++ソースコード（Bazelパッケージ）
    ├── BUILD                      # heartbeat_appバイナリターゲット
    ├── main.cc                    # エントリポイント・メインループ
    ├── camera/
    │   ├── BUILD
    │   ├── camera.h
    │   └── camera.cc              # V4L2カメララッパー
    ├── face/
    │   ├── BUILD
    │   ├── face_landmark_detector.h
    │   └── face_landmark_detector.cc  # MediaPipe顔ランドマークラッパー
    ├── renderer/
    │   ├── BUILD
    │   ├── renderer.h
    │   └── renderer.cc            # OpenCV GUIオーバーレイ
    ├── signal/
    │   ├── BUILD
    │   ├── rgb_sample.h           # プラットフォーム非依存のRGBデータ型
    │   ├── dft_utils.h / .cc      # DFT・パワースペクトル・stddev（pure C++）
    │   ├── bandpass_filter.h / .cc # ゼロ位相Butterworthバンドパスフィルタ（pure C++）
    │   └── signal_buffer.h / .cc  # 循環RGBバッファ（pure C++）
    ├── rppg/
    │   ├── BUILD
    │   ├── i_rppg_algorithm.h     # rPPGアルゴリズムの戦略インターフェース
    │   ├── chrom_algorithm.h / .cc # CHROMアルゴリズム（pure C++）
    │   ├── cheek_roi_extractor.h / .cc # ROI抽出（OpenCV/MediaPipe依存）
    │   └── rppg_pipeline.h / .cc  # 統合パイプライン
    └── tests/
        ├── BUILD
        ├── dft_utils_test.cc
        ├── signal_buffer_test.cc
        └── chrom_algorithm_test.cc
```

---

## ビルド手順

### 前提条件

- Docker Engine 20.10以降
- Docker Compose v2.0以降
- X11ディスプレイ環境（Linux）

### Dockerイメージのビルド

```bash
docker compose build
```

`docker compose run` の初回実行時に自動的にビルドされます。

### アプリのビルド

```bash
# CPUモード
docker compose run --rm dev /app/scripts/build.sh

# GPUモード
docker compose run --rm dev /app/scripts/build_gpu.sh
```

ビルド成功時のバイナリパス（コンテナ内）：
```
/opt/mediapipe/bazel-bin/heartbeat/heartbeat_app
```

### ビルド＆実行（一括）

```bash
docker compose run --rm dev /app/scripts/run.sh       # CPU
docker compose run --rm dev /app/scripts/run_gpu.sh   # GPU
```

---

## 開発ワークフロー

```mermaid
flowchart LR
    EDIT["ソースを編集\n./src/**"] --> REBUILD["コンテナ内で\n再ビルド"]
    REBUILD --> RUN["実行・確認\nGUIウィンドウ"]
    RUN --> EDIT
```

`./src` はコンテナ内の `/app/src` にバインドマウントされているため、ホスト側でのコード変更がイメージの再ビルドなしに即座に反映されます。

```bash
# インタラクティブシェルで起動
docker compose run --rm dev bash

# コンテナ内でビルド・実行サイクルを回す
bazel build -c opt --define MEDIAPIPE_DISABLE_GPU=1 //heartbeat:heartbeat_app
bazel run   -c opt --define MEDIAPIPE_DISABLE_GPU=1 //heartbeat:heartbeat_app -- \
    --device_id=0 --width=1280 --height=720
```

### Bazelキャッシュについて

`bazel-cache` Dockerボリュームはコンテナを削除しても保持されます。
クリーンビルドを行いたい場合：

```bash
docker volume rm heartbeat_bazel-cache
```

---

## 新しいモジュールの追加

```mermaid
flowchart TD
    A["src/mymodule/\nmymodule.h · mymodule.ccを作成"] --> B["BUILDファイルを記述"]
    B --> C["src/BUILDのdepsに追加"]
    C --> D["main.ccなどで\n#includeして使用"]
```

### 1. ソースファイルを作成

```
src/mymodule/
├── BUILD
├── mymodule.h
└── mymodule.cc
```

### 2. BUILDファイルを記述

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

### 3. `src/BUILD` の deps に追加

```python
cc_binary(
    name = "heartbeat_app",
    srcs = ["main.cc"],
    deps = [
        "//heartbeat/camera",
        "//heartbeat/face",
        "//heartbeat/mymodule",  # ← 追加
        "//heartbeat/renderer",
        "//heartbeat/rppg:rppg_pipeline",
        "//heartbeat/rppg:chrom_algorithm",
        ...
    ],
)
```

### 4. C++でインクルードして使用

```cpp
#include "heartbeat/mymodule/mymodule.h"
```

---

## コーディング規約

**Google C++ Style Guide** に準拠します。

| 項目 | 規約 |
|------|------|
| 名前空間 | `heartbeat::` |
| クラス名 | `UpperCamelCase` |
| メソッド名 | `snake_case` |
| メンバ変数 | `snake_case_`（末尾アンダースコア） |
| 定数 | `kUpperCamelCase` |
| インクルードガード | `HEARTBEAT_<PATH>_H_` |
| エラー処理 | `absl::Status` / `absl::StatusOr<T>` |
| コメント | 英語のみ |

---

## 主要な設計判断

### MediaPipeワークスペースへの統合

MediaPipeは独自のBazelワークスペースを持ちます。別ワークスペースを作成する代わりに、`src/` をMediaPipeワークスペース内に `heartbeat/` としてシンボリックリンクすることで、MediaPipeの全Bazelターゲット（OpenCVバインディング、Abseilなど）を追加設定なしで利用しています。

```
/opt/mediapipe/
├── WORKSPACE       ← MediaPipeのBazelワークスペースルート
└── heartbeat/      ← /app/src へのシンボリックリンク
```

### FFTWではなく直接DFTを実装

FFTWなどのFFTライブラリをMediaPipeのBazelワークスペースに追加するには `WORKSPACE` の複雑な編集が必要です。RGBバッファは最大でも `fps × 10` サンプル（30fpsなら300点）と小さいため、`compute_power_spectrum()` の直接O(N²) DFT実装で十分な速度が得られ、依存関係を最小限に保てます。

---

## トラブルシューティング（開発向け）

### `No such target '//heartbeat:...'`

ワークスペースのシンボリックリンクが作成されていない可能性があります。

```bash
# コンテナ内で確認
ls -la /opt/mediapipe/heartbeat

# 手動で再作成
ln -sf /app/src /opt/mediapipe/heartbeat
```

### 依存関係変更後のBazelキャッシュ不整合

```bash
bazel clean --expunge
```

### 顔ランドマークモデルが見つからない

```
Failed to create face landmark detector
```

モデルは `docker build` 時に自動ダウンロードされます。失敗している場合は手動で取得します：

```bash
# コンテナ内で
wget -O /opt/mediapipe/models/face_landmarker.task \
  "https://storage.googleapis.com/mediapipe-models/face_landmarker/face_landmarker/float16/latest/face_landmarker.task"
```

### NVIDIAのGPUモード

`docker-compose.yml` にGPUアクセスを追加します：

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

その後：

```bash
docker compose run --rm dev /app/scripts/run_gpu.sh
```
