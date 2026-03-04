#pragma once
#include <cstdint>
#include <string>

namespace heartbeat {

struct ServerConfig {
  std::string host = "0.0.0.0";
  uint16_t port = 8080;
  std::string web_root = "web";
  std::string model_path = "models/face_landmarker.task";
  double fps = 15.0;
  double buffer_seconds = 10.0;
  bool use_gpu = false;
  int thread_count = 2;
};

class HttpServer {
 public:
  explicit HttpServer(const ServerConfig& config);
  void run();   // blocks until stop()
  void stop();
 private:
  ServerConfig config_;
};

}  // namespace heartbeat
