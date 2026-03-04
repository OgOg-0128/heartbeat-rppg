#include "heartbeat/signal/signal_buffer.h"

#include "gtest/gtest.h"

namespace heartbeat {
namespace {

// Helper: create a sample with only the R channel set.
RgbSample make_sample(double r) { return {r, 0.0, 0.0}; }

// ---------------------------------------------------------------------------
// Construction
// ---------------------------------------------------------------------------

TEST(SignalBufferTest, InitiallyEmpty) {
  SignalBuffer buf(10);
  EXPECT_EQ(buf.size(), 0);
  EXPECT_TRUE(buf.snapshot().empty());
}

// ---------------------------------------------------------------------------
// push and size
// ---------------------------------------------------------------------------

TEST(SignalBufferTest, PushIncreasesSize) {
  SignalBuffer buf(5);
  buf.push(make_sample(1.0));
  EXPECT_EQ(buf.size(), 1);
  buf.push(make_sample(2.0));
  EXPECT_EQ(buf.size(), 2);
}

TEST(SignalBufferTest, SizeDoesNotExceedCapacity) {
  const int capacity = 3;
  SignalBuffer buf(capacity);
  for (int i = 0; i < 10; ++i) buf.push(make_sample(i));
  EXPECT_EQ(buf.size(), capacity);
}

// ---------------------------------------------------------------------------
// Circular eviction
// ---------------------------------------------------------------------------

TEST(SignalBufferTest, OldestSampleEvicted) {
  SignalBuffer buf(3);
  buf.push(make_sample(1.0));
  buf.push(make_sample(2.0));
  buf.push(make_sample(3.0));
  // Buffer is now full: [1, 2, 3]
  buf.push(make_sample(4.0));
  // After eviction: [2, 3, 4]
  auto snap = buf.snapshot();
  ASSERT_EQ(static_cast<int>(snap.size()), 3);
  EXPECT_DOUBLE_EQ(snap[0].r, 2.0);
  EXPECT_DOUBLE_EQ(snap[1].r, 3.0);
  EXPECT_DOUBLE_EQ(snap[2].r, 4.0);
}

// ---------------------------------------------------------------------------
// snapshot order
// ---------------------------------------------------------------------------

TEST(SignalBufferTest, SnapshotIsOldestToNewest) {
  SignalBuffer buf(5);
  for (double v = 1.0; v <= 4.0; v += 1.0) buf.push(make_sample(v));
  auto snap = buf.snapshot();
  ASSERT_EQ(static_cast<int>(snap.size()), 4);
  for (int i = 0; i < 4; ++i) {
    EXPECT_DOUBLE_EQ(snap[i].r, static_cast<double>(i + 1));
  }
}

TEST(SignalBufferTest, SnapshotDoesNotMutateBuffer) {
  SignalBuffer buf(5);
  buf.push(make_sample(1.0));
  buf.snapshot();  // call once
  EXPECT_EQ(buf.size(), 1);
  auto snap2 = buf.snapshot();  // call again
  EXPECT_EQ(static_cast<int>(snap2.size()), 1);
}

// ---------------------------------------------------------------------------
// clear
// ---------------------------------------------------------------------------

TEST(SignalBufferTest, ClearResetsToEmpty) {
  SignalBuffer buf(5);
  buf.push(make_sample(1.0));
  buf.push(make_sample(2.0));
  buf.clear();
  EXPECT_EQ(buf.size(), 0);
  EXPECT_TRUE(buf.snapshot().empty());
}

TEST(SignalBufferTest, PushAfterClearWorks) {
  SignalBuffer buf(3);
  buf.push(make_sample(9.0));
  buf.clear();
  buf.push(make_sample(7.0));
  EXPECT_EQ(buf.size(), 1);
  EXPECT_DOUBLE_EQ(buf.snapshot()[0].r, 7.0);
}

// ---------------------------------------------------------------------------
// RGB channels preserved
// ---------------------------------------------------------------------------

TEST(SignalBufferTest, AllChannelsPreserved) {
  SignalBuffer buf(2);
  buf.push({1.1, 2.2, 3.3});
  auto snap = buf.snapshot();
  EXPECT_NEAR(snap[0].r, 1.1, 1e-12);
  EXPECT_NEAR(snap[0].g, 2.2, 1e-12);
  EXPECT_NEAR(snap[0].b, 3.3, 1e-12);
}

}  // namespace
}  // namespace heartbeat
