#include <chrono>
#include <csignal>
#include <cstdlib>
#include <memory>
#include <string>

#include "absl/flags/flag.h"
#include "absl/flags/parse.h"
#include "absl/log/absl_log.h"

#include "heartbeat/camera/camera.h"
#include "heartbeat/face/face_landmark_detector.h"
#include "heartbeat/renderer/renderer.h"
#include "heartbeat/rppg/chrom_algorithm.h"
#include "heartbeat/rppg/rppg_pipeline.h"

// Command-line flags --------------------------------------------------------
ABSL_FLAG(int,         device_id,   0,                              "Camera device ID (e.g. 0 for /dev/video0)");
ABSL_FLAG(int,         width,       640,                            "Camera capture width in pixels");
ABSL_FLAG(int,         height,      480,                            "Camera capture height in pixels");
ABSL_FLAG(std::string, model_path,  "models/face_landmarker.task", "Path to the MediaPipe face landmarker model");
ABSL_FLAG(bool,        use_gpu,     false,                          "Enable GPU delegate for face landmark inference");

// Signal handling -----------------------------------------------------------
namespace {
volatile std::sig_atomic_t g_running = 1;
void signal_handler(int) { g_running = 0; }
}  // namespace

int main(int argc, char* argv[]) {
  absl::ParseCommandLine(argc, argv);

  // Gracefully handle Ctrl-C and SIGTERM.
  std::signal(SIGINT,  signal_handler);
  std::signal(SIGTERM, signal_handler);

  // --- Initialize camera ---------------------------------------------------
  heartbeat::Camera camera(absl::GetFlag(FLAGS_device_id),
                           absl::GetFlag(FLAGS_width),
                           absl::GetFlag(FLAGS_height));
  if (!camera.is_opened()) {
    ABSL_LOG(ERROR) << "Failed to open camera (device_id="
                    << absl::GetFlag(FLAGS_device_id) << ")";
    return EXIT_FAILURE;
  }
  ABSL_LOG(INFO) << "Camera opened (fps=" << camera.fps() << ")";

  // --- Initialize face landmark detector -----------------------------------
  auto detector_or =
      heartbeat::FaceLandmarkDetector::Create(absl::GetFlag(FLAGS_model_path),
                                              absl::GetFlag(FLAGS_use_gpu));
  if (!detector_or.ok()) {
    ABSL_LOG(ERROR) << "Failed to create face landmark detector: "
                    << detector_or.status();
    return EXIT_FAILURE;
  }
  auto detector = std::move(*detector_or);
  ABSL_LOG(INFO) << "Face landmark detector initialized";

  // --- Initialize renderer -------------------------------------------------
  heartbeat::Renderer renderer;

  // --- Initialize rPPG pipeline -------------------------------------------
  // Use the reported camera FPS for frequency calibration; fall back to 30 fps
  // if the driver does not expose this property.
  double camera_fps = camera.fps();
  if (camera_fps <= 0.0) camera_fps = 30.0;

  // Swap the algorithm here to experiment with different rPPG methods.
  auto algorithm = std::make_unique<heartbeat::ChromAlgorithm>();
  ABSL_LOG(INFO) << "rPPG algorithm: " << algorithm->name();

  heartbeat::RppgPipeline rppg_pipeline(std::move(algorithm), camera_fps,
                                        /*buffer_seconds=*/10.0);
  ABSL_LOG(INFO) << "RppgPipeline initialized (fps=" << camera_fps << ")";

  ABSL_LOG(INFO) << "Starting... Press ESC or 'q' to quit";

  // --- Main processing loop ------------------------------------------------
  auto start_time = std::chrono::steady_clock::now();
  cv::Mat frame;

  while (g_running) {
    if (!camera.read(frame)) {
      ABSL_LOG(WARNING) << "Failed to read frame";
      continue;
    }

    // Build a monotonically increasing timestamp (ms) from elapsed wall time.
    auto now = std::chrono::steady_clock::now();
    int64_t timestamp_ms =
        std::chrono::duration_cast<std::chrono::milliseconds>(now - start_time)
            .count();

    // Detect face landmarks and drive the rPPG pipeline.
    auto result = detector->detect(frame, timestamp_ms);
    if (result.ok()) {
      auto rois = rppg_pipeline.update(frame, *result);
      renderer.draw_landmarks(frame, *result);
      renderer.draw_bpm(frame, rppg_pipeline.bpm(), rois);
      renderer.draw_waveform(frame, rppg_pipeline.waveform());
      renderer.draw_spectrum(frame, rppg_pipeline.spectrum(),
                             camera_fps, rppg_pipeline.spectrum_n());
    } else {
      // No face detected — show "Measuring..." without any ROI overlay.
      renderer.draw_bpm(frame, std::nullopt, {});
    }

    renderer.show(frame);
    if (renderer.should_quit()) {
      break;
    }
  }

  camera.release();
  ABSL_LOG(INFO) << "Terminated";
  return EXIT_SUCCESS;
}
