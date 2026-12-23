#pragma once

#include <stddef.h>

#include <algorithm>

// Fixed-capacity ring buffer over caller-owned storage. It does no locking:
// the owner must serialize push() against copyRecent().
template <typename T>
class RingBuffer {
 public:
  void attach(T* storage, size_t capacity) {
    storage_ = storage;
    capacity_ = capacity;
    writeIndex_ = 0;
    size_ = 0;
  }

  void push(const T& value) {
    if (capacity_ == 0) {
      return;
    }
    storage_[writeIndex_] = value;
    writeIndex_ = (writeIndex_ + 1) % capacity_;
    if (size_ < capacity_) {
      ++size_;
    }
  }

  // Copies up to maxCount of the newest values, oldest first.
  size_t copyRecent(T* destination, size_t maxCount) const {
    if (destination == nullptr || capacity_ == 0) {
      return 0;
    }

    const size_t count = std::min(maxCount, size_);
    const size_t start = (writeIndex_ + capacity_ - count) % capacity_;
    const size_t untilWrap = std::min(count, capacity_ - start);
    std::copy(storage_ + start, storage_ + start + untilWrap, destination);
    std::copy(storage_, storage_ + (count - untilWrap),
              destination + untilWrap);
    return count;
  }

 private:
  T* storage_ = nullptr;
  size_t capacity_ = 0;
  size_t writeIndex_ = 0;
  size_t size_ = 0;
};
