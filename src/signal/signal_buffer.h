#ifndef HEARTBEAT_SIGNAL_SIGNAL_BUFFER_H_
#define HEARTBEAT_SIGNAL_SIGNAL_BUFFER_H_

#include <deque>
#include <vector>

#include "heartbeat/signal/rgb_sample.h"

namespace heartbeat {

// SignalBuffer is a fixed-capacity circular buffer of RgbSample values.
//
// When the buffer is at capacity, pushing a new sample evicts the oldest one.
// This ensures the algorithm always operates on a sliding window of the most
// recent data without allocating unbounded memory.
//
// Thread-safety: none. All access must be externally synchronized if used
// from multiple threads.
class SignalBuffer {
 public:
  // Constructs a buffer with the given maximum capacity.
  explicit SignalBuffer(int max_size);

  // Appends |sample| to the buffer.
  // When size() == max_size(), the oldest sample is removed first.
  void push(const RgbSample& sample);

  // Returns a copy of the buffer contents ordered oldest-to-newest.
  std::vector<RgbSample> snapshot() const;

  // Returns the current number of samples stored.
  int size() const;

  // Removes all samples from the buffer.
  void clear();

 private:
  int max_size_;
  std::deque<RgbSample> buf_;
};

}  // namespace heartbeat

#endif  // HEARTBEAT_SIGNAL_SIGNAL_BUFFER_H_
