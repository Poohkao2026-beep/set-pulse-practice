#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <new>
#include <optional>
#include <type_traits>
#include <utility>

namespace setpulse::core {

enum class RingPushStatus : unsigned char { Pushed, Full, ShutDown };

template <typename T, std::size_t Capacity> class MpmcRing {
  static_assert(Capacity > 1);
  static_assert((Capacity & (Capacity - 1)) == 0);

  struct alignas(64) Slot {
    std::atomic<std::size_t> sequence;
    std::aligned_storage_t<sizeof(T), alignof(T)> storage;
  };

public:
  MpmcRing() : slots_{} {
    for (std::size_t i = 0; i < Capacity; ++i) {
      slots_[i].sequence.store(i, std::memory_order_relaxed);
    }
  }

  MpmcRing(const MpmcRing &) = delete;
  MpmcRing &operator=(const MpmcRing &) = delete;

  ~MpmcRing() {
    for (std::size_t position = dequeue_position_.load(std::memory_order_relaxed);
         position < enqueue_position_.load(std::memory_order_relaxed); ++position) {
      Slot &slot = slots_[position & (Capacity - 1)];
      if (slot.sequence.load(std::memory_order_relaxed) == position + 1) {
        T &value = *reinterpret_cast<T *>(&slot.storage);
        value.~T();
      }
    }
  }

  RingPushStatus try_push(const T &value) {
    if (shutdown_.load(std::memory_order_acquire)) {
      return RingPushStatus::ShutDown;
    }
    std::size_t position = enqueue_position_.load(std::memory_order_relaxed);
    while (true) {
      const std::size_t index = position & (Capacity - 1);
      Slot &slot = slots_[index];
      const std::size_t sequence = slot.sequence.load(std::memory_order_acquire);
      const std::intptr_t difference =
          static_cast<std::intptr_t>(sequence) - static_cast<std::intptr_t>(position);
      if (difference == 0) {
        if (enqueue_position_.compare_exchange_weak(
                position, position + 1, std::memory_order_relaxed, std::memory_order_relaxed)) {
          ::new (static_cast<void *>(&slot.storage)) T(value);
          slot.sequence.store(position + 1, std::memory_order_release);
          return RingPushStatus::Pushed;
        }
      } else if (difference < 0) {
        return RingPushStatus::Full;
      } else {
        position = enqueue_position_.load(std::memory_order_relaxed);
      }
    }
  }

  RingPushStatus try_push(T &&value) {
    if (shutdown_.load(std::memory_order_acquire)) {
      return RingPushStatus::ShutDown;
    }
    std::size_t position = enqueue_position_.load(std::memory_order_relaxed);
    while (true) {
      const std::size_t index = position & (Capacity - 1);
      Slot &slot = slots_[index];
      const std::size_t sequence = slot.sequence.load(std::memory_order_acquire);
      const std::intptr_t difference =
          static_cast<std::intptr_t>(sequence) - static_cast<std::intptr_t>(position);
      if (difference == 0) {
        if (enqueue_position_.compare_exchange_weak(
                position, position + 1, std::memory_order_relaxed, std::memory_order_relaxed)) {
          ::new (static_cast<void *>(&slot.storage)) T(std::move(value));
          slot.sequence.store(position + 1, std::memory_order_release);
          return RingPushStatus::Pushed;
        }
      } else if (difference < 0) {
        return RingPushStatus::Full;
      } else {
        position = enqueue_position_.load(std::memory_order_relaxed);
      }
    }
  }

  template <typename... Args> RingPushStatus try_emplace(Args &&...args) {
    if (shutdown_.load(std::memory_order_acquire)) {
      return RingPushStatus::ShutDown;
    }
    std::size_t position = enqueue_position_.load(std::memory_order_relaxed);
    while (true) {
      const std::size_t index = position & (Capacity - 1);
      Slot &slot = slots_[index];
      const std::size_t sequence = slot.sequence.load(std::memory_order_acquire);
      const std::intptr_t difference =
          static_cast<std::intptr_t>(sequence) - static_cast<std::intptr_t>(position);
      if (difference == 0) {
        if (enqueue_position_.compare_exchange_weak(
                position, position + 1, std::memory_order_relaxed, std::memory_order_relaxed)) {
          ::new (static_cast<void *>(&slot.storage)) T(std::forward<Args>(args)...);
          slot.sequence.store(position + 1, std::memory_order_release);
          return RingPushStatus::Pushed;
        }
      } else if (difference < 0) {
        return RingPushStatus::Full;
      } else {
        position = enqueue_position_.load(std::memory_order_relaxed);
      }
    }
  }

  std::optional<T> try_pop() {
    std::size_t position = dequeue_position_.load(std::memory_order_relaxed);
    while (true) {
      const std::size_t index = position & (Capacity - 1);
      Slot &slot = slots_[index];
      const std::size_t sequence = slot.sequence.load(std::memory_order_acquire);
      const std::intptr_t difference =
          static_cast<std::intptr_t>(sequence) - static_cast<std::intptr_t>(position + 1);
      if (difference == 0) {
        if (dequeue_position_.compare_exchange_weak(
                position, position + 1, std::memory_order_relaxed, std::memory_order_relaxed)) {
          T &value = *reinterpret_cast<T *>(&slot.storage);
          T result = std::move(value);
          value.~T();
          slot.sequence.store(position + Capacity, std::memory_order_release);
          return result;
        }
      } else if (difference < 0) {
        return std::nullopt;
      } else {
        position = dequeue_position_.load(std::memory_order_relaxed);
      }
    }
  }

  bool empty() const {
    return dequeue_position_.load(std::memory_order_relaxed) ==
           enqueue_position_.load(std::memory_order_acquire);
  }

  bool full() const {
    const std::size_t produced = enqueue_position_.load(std::memory_order_acquire);
    const std::size_t consumed = dequeue_position_.load(std::memory_order_acquire);
    return produced - consumed >= Capacity;
  }

  std::size_t size() const {
    const std::size_t produced = enqueue_position_.load(std::memory_order_acquire);
    const std::size_t consumed = dequeue_position_.load(std::memory_order_acquire);
    return produced - consumed;
  }

  void shutdown() noexcept { shutdown_.store(true, std::memory_order_release); }

  bool is_shutdown() const noexcept { return shutdown_.load(std::memory_order_acquire); }

private:
  alignas(64) std::atomic<std::size_t> enqueue_position_{0};
  alignas(64) std::atomic<std::size_t> dequeue_position_{0};
  alignas(64) std::atomic<bool> shutdown_{false};
  Slot slots_[Capacity];
};

} // namespace setpulse::core
