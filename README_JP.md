# Heartbeat

[![Unit Tests](https://github.com/OgOg/heartbeat/actions/workflows/test.yml/badge.svg)](https://github.com/OgOg/heartbeat/actions/workflows/test.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)

Webカメラの映像から微細な皮膚色変化を解析し、リアルタイムで心拍数（BPM）を推定するアプリケーションです。

```mermaid
graph LR
    CAM[📷 カメラ] --> APP[heartbeat_app]
    APP --> WIN[🖥️ GUIウィンドウ\nBPM表示]
```

> English documentation → [README.md](README.md)

## 特徴

- **非接触で心拍数を計測** — ウェアラブルセンサー不要
- **リアルタイム表示** — ランドマーク・頬ROI・BPMテキストをカメラフレームレートで描画
- **CHROMアルゴリズム** — クロミナンスベースのrPPG（de Haan & Jeanne, 2013）、照明変動に頑健
- **CPUとGPUに対応** — コマンドラインフラグで切替
- **Docker環境** — Bazelキャッシュを永続化した再現性の高いビルド環境

## 動作要件

| 項目 | 要件 |
|------|------|
| OS | Linux（X11ディスプレイ環境） |
| Docker | Engine 20.10以降 |
| Docker Compose | v2.0以降 |
| カメラ | V4L2デバイス（例: `/dev/video0`） |
| ディスプレイ | X11対応のデスクトップ環境 |

## クイックスタート

```bash
# 1. リポジトリをクローン
git clone <repository-url>
cd heartbeat

# 2. DockerがX11サーバーに接続できるよう許可
xhost +local:docker

# 3. ビルド＆実行（初回はMediaPipeのコンパイルに30〜60分かかります）
docker compose run --rm dev /app/scripts/run.sh
```

ウィンドウにフォーカスした状態で **ESC** または **q** キーを押すと終了します。

## 使い方

### 実行（ビルド＋起動）

```bash
# CPUモード（デフォルト）
docker compose run --rm dev /app/scripts/run.sh

# GPUモード
docker compose run --rm dev /app/scripts/run_gpu.sh
```

### ビルドのみ

```bash
docker compose run --rm dev /app/scripts/build.sh      # CPU
docker compose run --rm dev /app/scripts/build_gpu.sh  # GPU
```

### インタラクティブシェル

```bash
docker compose run --rm dev bash
# コンテナ内
/app/scripts/run.sh
```

### フラグのカスタマイズ

コンテナ内でBazelを直接実行することで引数を変更できます。

```bash
bazel run -c opt --define MEDIAPIPE_DISABLE_GPU=1 //heartbeat:heartbeat_app -- \
    --device_id=0   \
    --width=1280    \
    --height=720    \
    --model_path=/opt/mediapipe/models/face_landmarker.task
```

### CLIフラグ一覧

| フラグ | 型 | デフォルト値 | 説明 |
|--------|-----|-------------|------|
| `--device_id` | `int` | `0` | カメラデバイス番号（`/dev/videoN` のN） |
| `--width` | `int` | `640` | キャプチャ幅（px） |
| `--height` | `int` | `480` | キャプチャ高さ（px） |
| `--model_path` | `string` | `models/face_landmarker.task` | 顔ランドマークモデルのパス |
| `--use_gpu` | `bool` | `false` | GPU推論を使用する場合は `true` |

> `run.sh` / `run_gpu.sh` はデフォルトで `--width=3840 --height=2160`（4K）を指定しています。
> カメラが非対応の場合、ドライバが自動的に最大解像度に丸めます。

## ドキュメント

| ドキュメント | 内容 |
|-------------|------|
| [仕様書](docs/specification_JP.md) | 機能要件・アルゴリズム詳細・パラメータ仕様 |
| [アーキテクチャ](docs/architecture_JP.md) | モジュール設計・クラス図・データフロー |
| [開発者ガイド](docs/development_JP.md) | ビルド手順・ディレクトリ構成・コーディング規約 |

## トラブルシューティング

**カメラが開けない**
```
Failed to open camera (device_id=0)
```
- `ls /dev/video*` でデバイスが存在するか確認してください。
- 他のアプリがカメラを使用していないか確認してください。
- `docker-compose.yml` の `devices` セクションを確認してください。

**ウィンドウが表示されない**
```
error: cannot connect to X server
```
- `echo $DISPLAY` で環境変数を確認してください（通常は `:0`）。
- `xhost +local:docker` を実行してから再度試してください。

**「Measuring...」が長時間続く**
- 顔をカメラに向けてください。
- 照明を明るくしてください（暗い環境では精度が低下します）。
- 起動後約 **2秒** でデータが蓄積し始め、最初のBPM値が表示されます。

## ライセンス

アプリケーションのソースコードはMITライセンスです。
使用しているライブラリのライセンスについては各プロジェクトを参照してください：

- [MediaPipe](https://github.com/google-ai-edge/mediapipe) — Apache 2.0
- [OpenCV](https://opencv.org/) — Apache 2.0
- [Abseil-C++](https://abseil.io/) — Apache 2.0

## 参考文献

de Haan, G., & Jeanne, V. (2013). *Robust Pulse Rate From Chrominance-Based rPPG*. IEEE Transactions on Biomedical Engineering, **60**(10), 2878–2886.
