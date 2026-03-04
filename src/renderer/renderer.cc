#include "heartbeat/renderer/renderer.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <optional>

#include "mediapipe/framework/port/opencv_highgui_inc.h"
#include "mediapipe/framework/port/opencv_imgproc_inc.h"

namespace heartbeat {

// MediaPipe Face Mesh landmark index pairs for facial contour connections.
// Indices refer to the 468-point face mesh topology.

// Outer face oval — used to draw the face boundary silhouette.
static const std::vector<std::pair<int, int>> kFaceOvalConnections = {
    {10, 338},  {338, 297}, {297, 332}, {332, 284}, {284, 251},
    {251, 389}, {389, 356}, {356, 454}, {454, 323}, {323, 361},
    {361, 288}, {288, 397}, {397, 365}, {365, 379}, {379, 378},
    {378, 400}, {400, 377}, {377, 152}, {152, 148}, {148, 176},
    {176, 149}, {149, 150}, {150, 136}, {136, 172}, {172, 58},
    {58, 132},  {132, 93},  {93, 234},  {234, 127}, {127, 162},
    {162, 21},  {21, 54},   {54, 103},  {103, 67},  {67, 109},
    {109, 10},
};

// Left eye contour connections.
static const std::vector<std::pair<int, int>> kLeftEyeConnections = {
    {33, 7},    {7, 163},   {163, 144}, {144, 145}, {145, 153},
    {153, 154}, {154, 155}, {155, 133}, {133, 173}, {173, 157},
    {157, 158}, {158, 159}, {159, 160}, {160, 161}, {161, 246},
    {246, 33},
};

// Right eye contour connections.
static const std::vector<std::pair<int, int>> kRightEyeConnections = {
    {263, 249}, {249, 390}, {390, 373}, {373, 374}, {374, 380},
    {380, 381}, {381, 382}, {382, 362}, {362, 398}, {398, 384},
    {384, 385}, {385, 386}, {386, 387}, {387, 388}, {388, 466},
    {466, 263},
};

// Lip contour connections (outer and inner lip boundary).
static const std::vector<std::pair<int, int>> kLipsConnections = {
    {61, 146},  {146, 91},  {91, 181},  {181, 84},  {84, 17},
    {17, 314},  {314, 405}, {405, 321}, {321, 375}, {375, 291},
    {291, 409}, {409, 270}, {270, 269}, {269, 267}, {267, 0},
    {0, 37},    {37, 39},   {39, 40},   {40, 185},  {185, 61},
};

Renderer::Renderer(const std::string& window_name)
    : window_name_(window_name) {}

void Renderer::draw_landmarks(cv::Mat& frame,
                               const FaceLandmarkerResult& result) {
  const int w = frame.cols;
  const int h = frame.rows;

  for (const auto& face_landmarks : result.face_landmarks) {
    const auto& landmarks = face_landmarks.landmarks;
    const auto num_landmarks = static_cast<int>(landmarks.size());

    // Draw all landmark points as small green dots.
    for (const auto& lm : landmarks) {
      int x = static_cast<int>(lm.x * w);
      int y = static_cast<int>(lm.y * h);
      cv::circle(frame, cv::Point(x, y), 1, cv::Scalar(0, 255, 0), -1);
    }

    // Helper lambda to draw a set of landmark index-pair connections.
    auto draw_connections =
        [&](const std::vector<std::pair<int, int>>& connections,
            const cv::Scalar& color) {
          for (const auto& [i, j] : connections) {
            if (i < num_landmarks && j < num_landmarks) {
              cv::Point p1(static_cast<int>(landmarks[i].x * w),
                           static_cast<int>(landmarks[i].y * h));
              cv::Point p2(static_cast<int>(landmarks[j].x * w),
                           static_cast<int>(landmarks[j].y * h));
              cv::line(frame, p1, p2, color, 1);
            }
          }
        };

    draw_connections(kFaceOvalConnections, cv::Scalar(200, 200, 200));  // grey
    draw_connections(kLeftEyeConnections,  cv::Scalar(0, 255, 255));    // cyan
    draw_connections(kRightEyeConnections, cv::Scalar(0, 255, 255));    // cyan
    draw_connections(kLipsConnections,     cv::Scalar(0, 0, 255));      // red
  }
}

void Renderer::draw_bpm(cv::Mat& frame,
                         const std::optional<double>& bpm,
                         const std::vector<cv::Rect>& rois) {
  // Highlight each cheek ROI with a yellow rectangle.
  for (const auto& roi : rois) {
    cv::rectangle(frame, roi, cv::Scalar(0, 255, 255), 2);
  }

  // Display BPM (or "Measuring...") at the bottom-left corner of the frame.
  const int text_x = 10;
  const int text_y = frame.rows - 20;

  if (bpm.has_value()) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "BPM: %.1f", *bpm);
    cv::putText(frame, buf, cv::Point(text_x, text_y),
                cv::FONT_HERSHEY_SIMPLEX, 1.2, cv::Scalar(0, 255, 0), 2);
  } else {
    cv::putText(frame, "Measuring...", cv::Point(text_x, text_y),
                cv::FONT_HERSHEY_SIMPLEX, 1.2, cv::Scalar(0, 200, 200), 2);
  }
}

void Renderer::draw_waveform(cv::Mat& frame,
                              const std::vector<double>& waveform) {
  if (static_cast<int>(waveform.size()) < 2) return;

  // Overlay area: bottom-left, above the BPM text (which sits at rows-20).
  const int margin = 10;
  const int w = frame.cols / 2;
  const int h = 90;
  const int x0 = margin;
  const int y0 = frame.rows - h - 40;

  // Semi-transparent black background.
  cv::Mat roi = frame(cv::Rect(x0, y0, w, h));
  cv::Mat bg = cv::Mat::zeros(h, w, roi.type());
  cv::addWeighted(bg, 0.6, roi, 0.4, 0, roi);
  cv::rectangle(frame, cv::Rect(x0, y0, w, h), cv::Scalar(60, 60, 60), 1);

  // Zero reference line at vertical centre.
  const int y_mid = y0 + h / 2;
  cv::line(frame, {x0, y_mid}, {x0 + w, y_mid}, cv::Scalar(50, 50, 50), 1);

  // Scale so the largest absolute value fills the panel (leaving 4 px margin).
  double max_abs = 0.0;
  for (double v : waveform) max_abs = std::max(max_abs, std::abs(v));
  if (max_abs < 1e-10) return;

  // Draw the waveform as a polyline (green).
  const int N = static_cast<int>(waveform.size());
  for (int i = 1; i < N; ++i) {
    const int x1 = x0 + (i - 1) * w / N;
    const int x2 = x0 + i * w / N;
    const int y1 =
        y_mid - static_cast<int>(waveform[i - 1] / max_abs * (h / 2 - 4));
    const int y2 =
        y_mid - static_cast<int>(waveform[i] / max_abs * (h / 2 - 4));
    cv::line(frame, {x1, y1}, {x2, y2}, cv::Scalar(0, 255, 0), 1);
  }
}

void Renderer::draw_spectrum(cv::Mat& frame,
                              const std::vector<double>& spectrum,
                              double fps, int n) {
  if (spectrum.empty() || n < 2 || fps <= 0.0) return;

  // Search range: 0.5 Hz (30 BPM) to 3.0 Hz (180 BPM).
  const int bin_min = static_cast<int>(std::ceil(0.5 * n / fps));
  const int bin_max = static_cast<int>(std::floor(3.0 * n / fps));
  if (bin_min >= bin_max ||
      bin_max >= static_cast<int>(spectrum.size())) return;

  // Panel position: bottom-right, same height as waveform panel.
  const int margin = 10;
  const int w = frame.cols / 2 - margin;
  const int h = 90;
  const int x0 = frame.cols / 2 + margin;
  const int y0 = frame.rows - h - 40;

  // Semi-transparent black background.
  cv::Mat roi_mat = frame(cv::Rect(x0, y0, w, h));
  cv::Mat bg = cv::Mat::zeros(h, w, roi_mat.type());
  cv::addWeighted(bg, 0.6, roi_mat, 0.4, 0, roi_mat);
  cv::rectangle(frame, cv::Rect(x0, y0, w, h), cv::Scalar(60, 60, 60), 1);

  // Find max power and peak bin in physiological range.
  double max_power = 0.0;
  int peak_bin = bin_min;
  for (int k = bin_min; k <= bin_max; ++k) {
    if (spectrum[k] > max_power) {
      max_power = spectrum[k];
      peak_bin = k;
    }
  }
  if (max_power < 1e-30) return;

  // Draw bars (cyan); peak bar is highlighted in red.
  const int num_bins = bin_max - bin_min + 1;
  const int bar_w = std::max(1, w / num_bins - 1);
  for (int k = bin_min; k <= bin_max; ++k) {
    const int bar_h =
        static_cast<int>(spectrum[k] / max_power * (h - 16));
    const int bx = x0 + (k - bin_min) * w / num_bins;
    const cv::Scalar color = (k == peak_bin)
        ? cv::Scalar(0, 80, 255)    // red (peak)
        : cv::Scalar(200, 200, 0);  // cyan (others)
    cv::rectangle(frame, cv::Rect(bx, y0 + h - bar_h, bar_w, bar_h),
                  color, -1);
  }

  // Vertical red marker line at peak bin centre.
  const int px =
      x0 + (peak_bin - bin_min) * w / num_bins + bar_w / 2;
  cv::line(frame, {px, y0}, {px, y0 + h}, cv::Scalar(0, 0, 255), 1);

  // Peak frequency label (top-left of panel).
  const double peak_freq = static_cast<double>(peak_bin) * fps / n;
  char label[48];
  std::snprintf(label, sizeof(label), "Peak: %.2fHz (%.0fBPM)",
                peak_freq, peak_freq * 60.0);
  cv::putText(frame, label, cv::Point(x0 + 4, y0 + 12),
              cv::FONT_HERSHEY_SIMPLEX, 0.4, cv::Scalar(255, 255, 255), 1);
}

void Renderer::show(const cv::Mat& frame) {
  cv::imshow(window_name_, frame);
  last_key_ = cv::waitKey(1);
}

bool Renderer::should_quit() const {
  return last_key_ == 27 || last_key_ == 'q';  // ESC or 'q'
}

}  // namespace heartbeat
