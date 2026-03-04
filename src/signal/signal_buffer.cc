#include "heartbeat/signal/signal_buffer.h"

namespace heartbeat {

SignalBuffer::SignalBuffer(int max_size) : max_size_(max_size) {}

void SignalBuffer::push(const RgbSample& sample) {
  if (static_cast<int>(buf_.size()) >= max_size_) {
    buf_.pop_front();  // evict the oldest sample
  }
  buf_.push_back(sample);
}

std::vector<RgbSample> SignalBuffer::snapshot() const {
  return std::vector<RgbSample>(buf_.begin(), buf_.end());
}

int SignalBuffer::size() const {
  return static_cast<int>(buf_.size());
}

void SignalBuffer::clear() {
  buf_.clear();
}

}  // namespace heartbeat
