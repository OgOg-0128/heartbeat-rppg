# 仕様書

> English version → [specification.md](specification.md)

## 概要

Heartbeatは、汎用Webカメラの映像から接触センサーなしでリアルタイムに心拍数を推定するアプリケーションです。皮膚表面の微細な色変化（血流による光吸収の変化）を映像から読み取る **rPPG（remote Photoplethysmography）** 技術を使用しています。

処理パイプラインの概要：

```mermaid
flowchart LR
    CAM[カメラ\nBGRフレーム] --> DET[顔ランドマーク\n検出]
    DET --> ROI[頬ROI\n抽出]
    ROI --> BUF[RGB信号\nバッファ]
    BUF --> CHROM[CHROM\nアルゴリズム]
    CHROM --> BPM[BPM推定値]
    BPM --> GUI[GUIオーバーレイ]
```

---

## 機能要件

| ID | 機能 | 説明 |
|----|------|------|
| F-01 | カメラ映像取得 | V4L2カメラデバイスからカメラのネイティブフレームレートでBGRフレームを取得する |
| F-02 | 顔ランドマーク検出 | MediaPipe Face Landmarkerでフレームごとに468点の3Dランドマークを検出する |
| F-03 | 頬ROI抽出 | ランドマーク座標から左右の頬領域を自動算出する |
| F-04 | 信号蓄積 | 頬ROIの平均RGB値を循環バッファに保存する |
| F-05 | BPM推定 | CHROMアルゴリズムでバッファ内の信号から心拍数を推定する |
| F-06 | 結果可視化 | ランドマーク・ROI矩形・BPM値をライブ映像にオーバーレイ表示する |
| F-07 | 終了操作 | **ESC** または **q** キーでアプリを終了できる |

## 非機能要件

| 項目 | 要件 |
|------|------|
| リアルタイム性 | カメラのフレームレートに追従して処理できること |
| 最初の推定値 | カメラ起動から **2秒以内** にBPM値を表示すること |
| 計測範囲 | 30〜180 BPM（0.5〜3.0 Hz） |
| 目標精度 | 十分な照明下で ±5 BPM 程度 |
| 移植性 | LinuxのDockerコンテナ内で動作すること |

---

## システム入出力

### 入力

| 入力 | 形式 | 説明 |
|------|------|------|
| カメラ映像 | V4L2デバイス — BGRフレーム | ライブ映像ソース |
| CLIフラグ | absl::flags形式 | 実行時設定 |

### 出力

| 出力 | 形式 | 説明 |
|------|------|------|
| GUIウィンドウ | OpenCV `imshow` | BPMオーバーレイ付き映像 |
| ログ | absl::log（stderr） | 起動・エラー・終了メッセージ |

---

## CLIフラグ仕様

```
heartbeat_app [フラグ...]
```

| フラグ | 型 | デフォルト値 | 説明 |
|--------|-----|-------------|------|
| `--device_id` | `int` | `0` | V4L2デバイス番号（`/dev/videoN` のN） |
| `--width` | `int` | `640` | キャプチャ幅（px）※ドライバがクランプする場合あり |
| `--height` | `int` | `480` | キャプチャ高さ（px）※ドライバがクランプする場合あり |
| `--model_path` | `string` | `models/face_landmarker.task` | MediaPipeモデルファイルのパス |
| `--use_gpu` | `bool` | `false` | GPU推論を有効にする場合は `true` |

> `run.sh` / `run_gpu.sh` では幅/高さが **3840×2160**（4K）に設定されています。

---

## 表示仕様

### GUIウィンドウ（ウィンドウ名: `"Heartbeat"`）

| 要素 | 色（BGR） | 説明 |
|------|---------|------|
| ランドマーク点 | `(0, 255, 0)` 緑 | 468点、半径1pxの円 |
| 顔の輪郭 | `(200, 200, 200)` 灰 | 36本の接続線 |
| 目の輪郭 | `(0, 255, 255)` 水色 | 左右各16本 |
| 唇の輪郭 | `(0, 0, 255)` 赤 | 20本 |
| 頬ROI | `(0, 255, 255)` 黄 | 2px幅の矩形 |
| BPMテキスト | `(0, 255, 0)` 緑 | `BPM: XX.X`、フォントスケール1.2、左下 |
| 計測中テキスト | `(0, 200, 200)` 水色 | バッファ蓄積中は `Measuring...` |

---

## アルゴリズム仕様：CHROM

### 概要

**CHROM（Chrominance-based rPPG）アルゴリズム**は、de Haan & Jeanne（2013）が提案したクロミナンス信号を使った心拍推定手法です。正規化されたRGBチャンネルからクロミナンス信号を構築し、鏡面反射ノイズを抑制しながら血流パルスを抽出します。

```mermaid
flowchart TD
    F[映像フレーム] --> ROI[頬ROIの算出\nランドマークから]
    ROI --> RGB[ROIごとの\n平均RGB抽出]
    RGB --> BUF[循環バッファに蓄積\nfps × 10秒]
    BUF --> RDY{バッファ ≥ fps × 2秒?}
    RDY -- No --> SKIP[ROIを返す\nBPM = nullopt]
    RDY -- Yes --> NORM[チャンネル正規化\nRn = R / mean_R  など]
    NORM --> CHROM[クロミナンス信号\nX = 3Rn − 2Gn\nY = 1.5Rn + Gn − 1.5Bn]
    CHROM --> ALPHA[α = std_X / std_Y]
    ALPHA --> SIG[合成信号\nS = X − α·Y]
    SIG --> WIN[Hanning窓を適用]
    WIN --> DFT[パワースペクトル\n|DFT|²]
    DFT --> PEAK[ピーク周波数を検索\n0.5 – 3.0 Hz]
    PEAK --> BPM[BPM = peak_freq × 60]
```

### Step 1 — 頬ROIの算出

MediaPipeの468点顔メッシュから使用するランドマークインデックス：

| 頬 | 目の外角 | 目の内角 | 口角 |
|----|---------|---------|------|
| 左頬 | 33 | 133 | 61 |
| 右頬 | 263 | 362 | 291 |

```
目中心     = midpoint(目の外角, 目の内角)
頬中心     = midpoint(目中心, 口角)
ROI半辺長  = distance(目中心, 口角) / 3
```

算出した正方形ROIはフレーム境界でクリッピングされます。

### Step 2 — 信号蓄積パラメータ

| パラメータ | 値 | 説明 |
|-----------|-----|------|
| バッファサイズ | `fps × 10秒` | 保持するサンプルの最大数 |
| 最小サンプル数 | `fps × 2秒` | 最初のBPM出力の閾値 |
| 更新間隔 | `fps × 0.25` フレームごと | BPM再計算の頻度 |

### Step 3 — CHROM信号生成

```
Rn[i] = R[i] / mean(R)
Gn[i] = G[i] / mean(G)
Bn[i] = B[i] / mean(B)

X[i] = 3·Rn[i] − 2·Gn[i]
Y[i] = 1.5·Rn[i] + Gn[i] − 1.5·Bn[i]

α = std(X) / std(Y)
S[i] = (X[i] − α·Y[i]) · w[i]    # w[i]: Hanning窓
```

### Step 4 — スペクトル解析とピーク検出

直接DFT（O(N²)）をSに適用します（Nは最大fps × 10、例: 30fpsで300サンプル）。0.5〜3.0 Hz内のピーク周波数ビンをBPMに変換します：

```
df      = fps / N          # 周波数分解能（Hz/bin）
k_min   = ceil(0.5 / df)
k_max   = floor(3.0 / df)
peak_k  = argmax(power[k_min .. k_max])
BPM     = peak_k × df × 60
```

---

## 顔ランドマーク検出仕様

| パラメータ | 値 |
|-----------|-----|
| モデル | MediaPipe Face Landmarker（float16） |
| ランドマーク数 | 468点 |
| 実行モード | `VIDEO`（単調増加タイムスタンプ必須） |
| 最大検出顔数 | 1 |
| 顔検出信頼度閾値 | 0.5 |
| 顔存在信頼度閾値 | 0.5 |
| トラッキング信頼度閾値 | 0.5 |
| GPUデリゲート | `--use_gpu=true` 時に有効 |

---

## カメラ仕様

| 項目 | 詳細 |
|------|------|
| バックエンド | OpenCV `cv::VideoCapture`（V4L2） |
| カラーフォーマット | BGR（OpenCVデフォルト） |
| 解像度 | `CAP_PROP_FRAME_WIDTH/HEIGHT` でリクエスト、ドライバがクランプする場合あり |
| FPS取得 | `CAP_PROP_FPS`、取得不可の場合は **30 fps** にフォールバック |

---

## ビルドシステム仕様

| 項目 | 詳細 |
|------|------|
| ビルドツール | Bazel（Bazelisk経由で自動バージョン選択） |
| ワークスペース | MediaPipe Bazelワークスペースに統合 |
| 統合方法 | `/opt/mediapipe/heartbeat` → `/app/src` へのシンボリックリンク |
| 最適化レベル | `-c opt`（リリースビルド） |
| CPUモードフラグ | `--define MEDIAPIPE_DISABLE_GPU=1` |
| GPUモードフラグ | `--copt -DMESA_EGL_NO_X11_HEADERS --copt -DEGL_NO_X11` |
| モデルダウンロード | `docker build` 時にGoogle Cloud Storageから自動取得 |
