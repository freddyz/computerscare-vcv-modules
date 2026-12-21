#pragma once
#include <atomic>
#include <memory>

namespace phlooper {
// Playback owns writes. File snapshots may read the same samples without
// stopping playback; references keep replaced buffers alive until saving ends.
struct AudioSample {
  std::atomic<float> value;
  AudioSample() noexcept {}
  AudioSample(const AudioSample& other) noexcept : value(float(other)) {}
  operator float() const noexcept {
    return value.load(std::memory_order_relaxed);
  }
  AudioSample& operator=(float sample) noexcept {
    value.store(sample, std::memory_order_relaxed);
    return *this;
  }
  AudioSample& operator=(const AudioSample& other) noexcept {
    return *this = float(other);
  }
};
static_assert(ATOMIC_INT_LOCK_FREE == 2,
              "Audio samples require lock-free words");
struct AudioBuffer {
  std::shared_ptr<AudioSample> samples;
  void allocate(int size) {
    samples.reset(new AudioSample[size], std::default_delete<AudioSample[]>());
  }
  AudioSample* get() const { return samples.get(); }
  AudioSample& operator[](int index) const { return get()[index]; }
};
}  // namespace phlooper
