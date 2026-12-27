#pragma once

#include <atomic>

#include "bounded_queue_storage.h"
#include "policy/concurrency_policy.h"
#include "details/adaptive_waiter.h"

namespace lwlog::details
{
    template<std::size_t Capacity, typename T, typename OverflowPolicy, typename ConcurrencyModelPolicy>
    struct bounded_queue
    {
        static_assert(Capacity && (Capacity & (Capacity - 1)) == 0, "Capacity must be a power of 2");

        static constexpr auto cache_line_size{ 64 };

    public:
        template<typename... Args>
        void enqueue(Args&&... args);

        template<std::size_t BatchSize, typename Fn>
        bool try_consume_batch(Fn&& fn);

        bool is_empty() const;

    private:
        template<typename... Args> bool try_enqueue(std::size_t write_index, Args&&... args);
        template<typename... Args> void enqueue_impl([[maybe_unused]] spsc_model_policy, Args&&... args);
        template<typename... Args> void enqueue_impl([[maybe_unused]] mpsc_model_policy, Args&&... args);

    private:
        bounded_queue_storage<T, Capacity> m_storage;

        alignas(cache_line_size) std::atomic_size_t m_write_index{};
        std::size_t m_cached_read_index{};

        alignas(cache_line_size) std::atomic_size_t m_read_index{};
        std::size_t m_cached_write_index{};

        alignas(cache_line_size) std::atomic_flag m_mpsc_lock{ ATOMIC_FLAG_INIT };
    };
}

#include "bounded_queue_impl.h"