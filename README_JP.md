# Heartbeat

[![Unit Tests](https://github.com/OgOg/heartbeat/actions/workflows/test.yml/badge.svg)](https://github.com/OgOg/heartbeat/actions/workflows/test.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)

Webカメラの映像から微細な皮膚色変化を解析し、リアルタイムで心拍数（BPM）を推定するアプリケーションです。

```mermaid
graph LR
    subgraph "パターン1 — デスクトップアプリ（Linux）"
        CAM[📷 V4L2カメラ] --> APP[heartbeat_app]
        APP --> WIN[🖥️ X11ウィンドウ]
    end

    subgraph "パターン3 — Webアプリ（OS問わず）"
        BR[🌐 ブラウザ] -->|JPEGフレーム / WebSocket| SRV[heartbeat_web]
        SRV -->|JSON BPM + ランドマーク| BR
    end
```

> English documentation → [README.md](README.md)

## 特徴

- **非接触で心拍数を計測** — ウェアラブルセンサー不要
- **リアルタイム表示** — ランドマーク・頬ROI・波形・スペクトルを描画
- **CHROMアルゴリズム** — クロミナンスベースのrPPG（de Haan & Jeanne, 2013）、照明変動に頑健
- **2つの実行モード** — デスクトップアプリ（Linux/X11）とWebアプリ（OS問わず）
- **Docker環境** — Bazelキャッシュを永続化した再現性の高いビルド環境

## 動作要件

### Webアプリモード（パターン3）— macOS / Windows 推奨

| 項目 | 要件 |
|------|------|
| OS | 任意（macOS・Linux・Windows） |
| Docker | Engine 20.10以降・Docker Compose v2.0以降 |
| ブラウザ | Chrome・Firefox・Safari・Edge（WebRTC対応） |

### デスクトップアプリモード（パターン1）— Linuxのみ

| 項目 | 要件 |
|------|------|
| OS | Linux（X11ディスプレイ環境） |
| Docker | Engine 20.10以降 |
| Docker Compose | v2.0以降 |
| カメラ | V4L2デバイス（例: `/dev/video0`） |
| ディスプレイ | X11対応のデスクトップ環境 |

## クイックスタート

### Webアプリ（OS問わず）

```bash
# 1. リポジトリをクローン
git clone <repository-url>
cd heartbeat

# 2. Webサーバーを起動（初回はコンパイルに20〜40分かかります）
docker compose up web

# 3. ブラウザを開く
open http://localhost:8080   # macOS
# 他のOSでは http://localhost:8080 をブラウザで開く

# 4. 「Start」をクリックしてカメラを許可 → 約10秒後にBPMが表示されます
```

### デスクトップアプリ（Linuxのみ）

```bash
# 1. DockerがX11サーバーに接続できるよう許可
xhost +local:docker

# 2. ビルド＆実行（初回はMediaPipeのコンパイルに30〜60分かかります）
docker compose run --rm dev /app/scripts/run.sh
```

ウィンドウにフォーカスした状態で **ESC** または **q** キーを押すと終了します。

## 使い方

### Webアプリ（`heartbeat_web`）

```bash
# 起動（初回はビルドが実行されます）
docker compose up web

# 停止
docker compose down web
```

**http://localhost:8080** を開き、「Start」をクリックしてカメラを許可してください。
約10秒の計測後にBPMが表示されます。

#### Webアプリ CLIフラグ

| フラグ | 型 | デフォルト値 | 説明 |
|--------|-----|-------------|------|
| `--port` | `uint16` | `8080` | HTTP/WebSocketポート番号 |
| `--web_root` | `string` | `web` | 静的ファイルディレクトリ |
| `--model_path` | `string` | `models/face_landmarker.task` | 顔ランドマークモデルのパス |
| `--threads` | `int` | `2` | IOスレッド数 |

### デスクトップアプリ（`heartbeat_app`）

```bash
# CPUモード（デフォルト）
docker compose run --rm dev /app/scripts/run.sh

# GPUモード
docker compose run --rm dev /app/scripts/run_gpu.sh
```

#### デスクトップアプリ CLIフラグ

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

**ブラウザから `localhost:8080` に接続できない**
- `docker compose ps` でコンテナが実行中か確認してください。
- 停止していた場合は `docker compose up web` で再起動してください。

**ブラウザでカメラの許可が求められない / 拒否される**
- アドレスバーのカメラアイコンをクリックして許可してください。
- macOSの場合はシステム設定 → プライバシーとセキュリティ → カメラ でブラウザを許可してください。

**Webアプリで「--」が長時間表示される**
- 顔をカメラにはっきり映してください。照明を明るくしてください。
- 最初のBPM値が表示されるまで約 **10秒** かかります。

**カメラが開けない（デスクトップアプリ）**
```
Failed to open camera (device_id=0)
```
- `ls /dev/video*` でデバイスが存在するか確認してください。
- 他のアプリがカメラを使用していないか確認してください。
- `docker-compose.yml` の `devices` セクションを確認してください。

**ウィンドウが表示されない（デスクトップアプリ）**
```
error: cannot connect to X server
```
- `echo $DISPLAY` で環境変数を確認してください（通常は `:0`）。
- `xhost +local:docker` を実行してから再度試してください。

## ライセンス

アプリケーションのソースコードはMITライセンスです。
使用しているライブラリのライセンスについては各プロジェクトを参照してください：

- [MediaPipe](https://github.com/google-ai-edge/mediapipe) — Apache 2.0
- [OpenCV](https://opencv.org/) — Apache 2.0
- [Abseil-C++](https://abseil.io/) — Apache 2.0
- [Boost.Beast](https://www.boost.org/doc/libs/release/libs/beast/) — BSL-1.0
- [nlohmann/json](https://github.com/nlohmann/json) — MIT

## 参考文献

de Haan, G., & Jeanne, V. (2013). *Robust Pulse Rate From Chrominance-Based rPPG*. IEEE Transactions on Biomedical Engineering, **60**(10), 2878–2886.
