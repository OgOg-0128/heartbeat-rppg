#include <cstdint>
#include <string>

#include "absl/flags/flag.h"
#include "absl/flags/parse.h"
#include "absl/log/absl_log.h"
#include "heartbeat/server/http_server.h"

ABSL_FLAG(uint16_t, port, 8080, "HTTP/WebSocket port");
ABSL_FLAG(std::string, web_root, "web", "Static file root directory");
ABSL_FLAG(std::string, model_path, "models/face_landmarker.task",
          "Path to the face_landmarker.task model file");
ABSL_FLAG(int, threads, 2, "Number of IO threads");

int main(int argc, char* argv[]) {
  absl::ParseCommandLine(argc, argv);

  heartbeat::ServerConfig config;
  config.port = absl::GetFlag(FLAGS_port);
  config.web_root = absl::GetFlag(FLAGS_web_root);
  config.model_path = absl::GetFlag(FLAGS_model_path);
  config.thread_count = absl::GetFlag(FLAGS_threads);

  ABSL_LOG(INFO) << "Starting heartbeat web server on port " << config.port;
  ABSL_LOG(INFO) << "Serving files from: " << config.web_root;
  ABSL_LOG(INFO) << "Model: " << config.model_path;

  heartbeat::HttpServer server(config);
  server.run();

  return 0;
}
