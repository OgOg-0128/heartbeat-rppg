#include "heartbeat/server/http_server.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include <boost/asio.hpp>
#include <boost/beast/core.hpp>
#include <boost/beast/http.hpp>
#include <boost/beast/websocket.hpp>
#include <nlohmann/json.hpp>

#include "absl/log/absl_log.h"
#include "heartbeat/face/face_landmark_detector.h"
#include "heartbeat/rppg/chrom_algorithm.h"
#include "heartbeat/rppg/rppg_pipeline.h"
#include "mediapipe/framework/port/opencv_imgcodecs_inc.h"

namespace heartbeat {

namespace beast = boost::beast;
namespace http = beast::http;
namespace ws = beast::websocket;
namespace net = boost::asio;
using tcp = net::ip::tcp;
using json = nlohmann::json;

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

static bool str_ends_with(const std::string& s, const std::string& suffix) {
  return s.size() >= suffix.size() &&
         s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

static std::string mime_type(const std::string& path) {
  if (str_ends_with(path, ".html")) return "text/html";
  if (str_ends_with(path, ".js"))   return "application/javascript";
  if (str_ends_with(path, ".css"))  return "text/css";
  if (str_ends_with(path, ".png"))  return "image/png";
  if (str_ends_with(path, ".ico"))  return "image/x-icon";
  return "application/octet-stream";
}

// ---------------------------------------------------------------------------
// WebSocketSession — one per browser tab
// ---------------------------------------------------------------------------

class WebSocketSession : public std::enable_shared_from_this<WebSocketSession> {
 public:
  WebSocketSession(tcp::socket socket, const ServerConfig& config,
                   http::request<http::string_body> req)
      : ws_(std::move(socket)), config_(config), req_(std::move(req)) {}

  void run() {
    // Accept using the already-parsed HTTP upgrade request.
    ws_.set_option(ws::stream_base::timeout::suggested(beast::role_type::server));
    ws_.async_accept(req_,
        beast::bind_front_handler(&WebSocketSession::on_accept, shared_from_this()));
  }

 private:
  void on_accept(beast::error_code ec) {
    if (ec) {
      ABSL_LOG(WARNING) << "WS accept: " << ec.message();
      return;
    }

    // Initialize detector and pipeline.
    auto det = FaceLandmarkDetector::Create(config_.model_path, config_.use_gpu);
    if (!det.ok()) {
      ABSL_LOG(ERROR) << "Detector init failed: " << det.status();
      return;
    }
    detector_ = std::move(*det);
    pipeline_ = std::make_unique<RppgPipeline>(
        std::make_unique<ChromAlgorithm>(), config_.fps, config_.buffer_seconds);

    session_start_ = std::chrono::steady_clock::now();
    ws_.binary(true);
    do_read();
  }

  void do_read() {
    buf_.clear();
    ws_.async_read(buf_,
        beast::bind_front_handler(&WebSocketSession::on_read, shared_from_this()));
  }

  void on_read(beast::error_code ec, std::size_t /*bytes*/) {
    if (ec == ws::error::closed) return;
    if (ec) {
      ABSL_LOG(WARNING) << "WS read: " << ec.message();
      return;
    }
    handle_frame();
  }

  void handle_frame() {
    // Decode JPEG.
    auto data = buf_.data();
    std::vector<uint8_t> jpeg(
        reinterpret_cast<const uint8_t*>(data.data()),
        reinterpret_cast<const uint8_t*>(data.data()) + data.size());
    cv::Mat frame = cv::imdecode(jpeg, cv::IMREAD_COLOR);
    if (frame.empty()) {
      send_and_read("{}");
      return;
    }

    // Timestamp in ms since session start.
    auto now = std::chrono::steady_clock::now();
    int64_t ts_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        now - session_start_).count();

    auto det_result = detector_->detect(frame, ts_ms);
    if (!det_result.ok()) {
      send_and_read("{}");
      return;
    }

    auto rois = pipeline_->update(frame, *det_result);
    auto bpm_opt = pipeline_->bpm();

    // Build JSON response.
    json resp;
    resp["measuring"] = !bpm_opt.has_value();
    resp["bpm"] = bpm_opt.value_or(0.0);

    // Landmarks (first face only).
    json lm_arr = json::array();
    if (!det_result->face_landmarks.empty()) {
      for (const auto& lm : det_result->face_landmarks[0].landmarks) {
        lm_arr.push_back({{"x", lm.x}, {"y", lm.y}});
      }
    }
    resp["landmarks"] = lm_arr;

    // ROIs normalized by frame size.
    json roi_arr = json::array();
    for (const auto& r : rois) {
      roi_arr.push_back({
          {"x", static_cast<double>(r.x) / frame.cols},
          {"y", static_cast<double>(r.y) / frame.rows},
          {"w", static_cast<double>(r.width) / frame.cols},
          {"h", static_cast<double>(r.height) / frame.rows},
      });
    }
    resp["rois"] = roi_arr;

    // Waveform and spectrum.
    resp["waveform"] = pipeline_->waveform();
    resp["spectrum"] = pipeline_->spectrum();
    resp["spectrum_n"] = pipeline_->spectrum_n();

    send_and_read(resp.dump());
  }

  void send_and_read(const std::string& msg) {
    auto buf = std::make_shared<std::string>(msg);
    ws_.text(true);
    ws_.async_write(net::buffer(*buf),
        [self = shared_from_this(), buf](beast::error_code ec, std::size_t) {
          if (ec) {
            ABSL_LOG(WARNING) << "WS write: " << ec.message();
            return;
          }
          self->do_read();
        });
  }

  ws::stream<beast::tcp_stream> ws_;
  ServerConfig config_;
  http::request<http::string_body> req_;
  beast::flat_buffer buf_;
  std::unique_ptr<FaceLandmarkDetector> detector_;
  std::unique_ptr<RppgPipeline> pipeline_;
  std::chrono::steady_clock::time_point session_start_;
};

// ---------------------------------------------------------------------------
// HttpSession — serves static files or upgrades to WebSocket
// ---------------------------------------------------------------------------

class HttpSession : public std::enable_shared_from_this<HttpSession> {
 public:
  explicit HttpSession(tcp::socket socket, const ServerConfig& config)
      : stream_(std::move(socket)), config_(config) {}

  void run() { do_read(); }

 private:
  void do_read() {
    req_ = {};
    stream_.expires_after(std::chrono::seconds(30));
    http::async_read(stream_, buf_, req_,
        beast::bind_front_handler(&HttpSession::on_read, shared_from_this()));
  }

  void on_read(beast::error_code ec, std::size_t) {
    if (ec == http::error::end_of_stream) {
      stream_.socket().shutdown(tcp::socket::shutdown_send, ec);
      return;
    }
    if (ec) return;

    // WebSocket upgrade — pass the already-parsed request to avoid re-reading.
    if (ws::is_upgrade(req_)) {
      std::make_shared<WebSocketSession>(
          stream_.release_socket(), config_, std::move(req_))->run();
      return;
    }

    handle_http();
  }

  void handle_http() {
    std::string target = std::string(req_.target());
    if (target == "/" || target.empty()) target = "/index.html";

    // Strip query string.
    auto q = target.find('?');
    if (q != std::string::npos) target = target.substr(0, q);

    std::filesystem::path file_path =
        std::filesystem::path(config_.web_root) /
        target.substr(1);  // remove leading '/'

    beast::error_code fec;
    http::file_body::value_type body;
    body.open(file_path.c_str(), beast::file_mode::scan, fec);

    if (fec) {
      // 404 — keep response alive with shared_ptr until async_write completes.
      auto res = std::make_shared<http::response<http::string_body>>();
      res->result(http::status::not_found);
      res->version(req_.version());
      res->keep_alive(false);
      res->set(http::field::content_type, "text/plain");
      res->body() = "Not found: " + std::string(req_.target());
      res->prepare_payload();
      http::async_write(stream_, *res,
          [self = shared_from_this(), res](beast::error_code, std::size_t) {
            beast::error_code sec;
            self->stream_.socket().shutdown(tcp::socket::shutdown_send, sec);
          });
      return;
    }

    // 200 — keep response alive with shared_ptr until async_write completes.
    auto res = std::make_shared<http::response<http::file_body>>();
    res->result(http::status::ok);
    res->version(req_.version());
    res->keep_alive(req_.keep_alive());
    res->set(http::field::content_type, mime_type(file_path.string()));
    res->content_length(body.size());
    res->body() = std::move(body);
    res->prepare_payload();
    bool close = res->need_eof();
    http::async_write(stream_, *res,
        [self = shared_from_this(), res, close](beast::error_code ec, std::size_t) {
          if (ec) return;
          if (close) {
            beast::error_code sec;
            self->stream_.socket().shutdown(tcp::socket::shutdown_send, sec);
          } else {
            self->do_read();
          }
        });
  }

  beast::tcp_stream stream_;
  beast::flat_buffer buf_;
  http::request<http::string_body> req_;
  ServerConfig config_;
};

// ---------------------------------------------------------------------------
// Listener — accepts TCP connections
// ---------------------------------------------------------------------------

class Listener : public std::enable_shared_from_this<Listener> {
 public:
  Listener(net::io_context& ioc, tcp::endpoint endpoint,
           const ServerConfig& config)
      : ioc_(ioc), acceptor_(ioc), config_(config) {
    beast::error_code ec;
    acceptor_.open(endpoint.protocol(), ec);
    acceptor_.set_option(net::socket_base::reuse_address(true), ec);
    acceptor_.bind(endpoint, ec);
    acceptor_.listen(net::socket_base::max_listen_connections, ec);
    if (ec) ABSL_LOG(FATAL) << "Listener: " << ec.message();
  }

  void run() { do_accept(); }

 private:
  void do_accept() {
    acceptor_.async_accept(
        net::make_strand(ioc_),
        beast::bind_front_handler(&Listener::on_accept, shared_from_this()));
  }

  void on_accept(beast::error_code ec, tcp::socket socket) {
    if (ec) {
      ABSL_LOG(WARNING) << "Accept: " << ec.message();
    } else {
      std::make_shared<HttpSession>(std::move(socket), config_)->run();
    }
    do_accept();
  }

  net::io_context& ioc_;
  tcp::acceptor acceptor_;
  ServerConfig config_;
};

// ---------------------------------------------------------------------------
// HttpServer
// ---------------------------------------------------------------------------

HttpServer::HttpServer(const ServerConfig& config) : config_(config) {}

void HttpServer::run() {
  net::io_context ioc{config_.thread_count};

  auto const address = net::ip::make_address(config_.host);
  auto listener = std::make_shared<Listener>(
      ioc,
      tcp::endpoint{address, config_.port},
      config_);
  listener->run();

  ABSL_LOG(INFO) << "Listening on http://" << config_.host
                 << ":" << config_.port;

  std::vector<std::thread> threads;
  threads.reserve(config_.thread_count - 1);
  for (int i = 0; i < config_.thread_count - 1; ++i) {
    threads.emplace_back([&ioc] { ioc.run(); });
  }
  ioc.run();
  for (auto& t : threads) t.join();
}

void HttpServer::stop() {
  // ioc.stop() would be needed here for graceful shutdown; omitted for brevity.
}

}  // namespace heartbeat
