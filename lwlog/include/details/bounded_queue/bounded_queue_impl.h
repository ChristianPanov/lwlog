#pragma once

#include "bounded_queue.h"

namespace lwlog::details
{
    template<std::size_t Capacity, typename T, typename OverflowPolicy, typename ConcurrencyModelPolicy>
    template<typename... Args>
    void bounded_queue<Capacity, T, OverflowPolicy, ConcurrencyModelPolicy>::enqueue(Args&&... args)
    {
        this->enqueue_impl(ConcurrencyModelPolicy{}, std::forward<Args>(args)...);
    }

    template<std::size_t Capacity, typename T, typename OverflowPolicy, typename ConcurrencyModelPolicy>
    template<typename ...Args>
    bool bounded_queue<Capacity, T, OverflowPolicy, ConcurrencyModelPolicy>::try_enqueue(std::size_t write_index, Args&& ...args)
    {
        if (write_index - m_cached_read_index >= Capacity)
        {
            m_cached_read_index = m_read_index.load(std::memory_order_acquire);
            if (write_index - m_cached_read_index >= Capacity)
            {
                return false;
            }
        }

        m_storage.construct_at(write_index, std::forward<Args>(args)...);
        m_write_index.store(write_index + 1, std::memory_order_release);

        return true;
    }

    template<std::size_t Capacity, typename T, typename OverflowPolicy, typename ConcurrencyModelPolicy>
    template<typename... Args>
    void bounded_queue<Capacity, T, OverflowPolicy, ConcurrencyModelPolicy>::enqueue_impl(
        [[maybe_unused]] spsc_model_policy, Args&&... args)
    {
        const std::size_t write_index{ m_write_index.load(std::memory_order_relaxed) };

        while (!this->try_enqueue(write_index, std::forward<Args>(args)...))
        {
            if constexpr (OverflowPolicy::block_on_full)
            {
                LWLOG_CPU_PAUSE();
            }
            else
            {
                return;
            }
        }
    }

    template<std::size_t Capacity, typename T, typename OverflowPolicy, typename ConcurrencyModelPolicy>
    template<typename... Args>
    void bounded_queue<Capacity, T, OverflowPolicy, ConcurrencyModelPolicy>::enqueue_impl(
        [[maybe_unused]] mpsc_model_policy, Args&&... args)
    {
        for (;;)
        {
            while (m_mpsc_lock.test_and_set(std::memory_order_acquire))
            {
                LWLOG_CPU_PAUSE();
            }

            const std::size_t write_index{ m_write_index.load(std::memory_order_relaxed) };
            const bool enqueued{ this->try_enqueue(write_index, std::forward<Args>(args)...) };

            m_mpsc_lock.clear((std::memory_order_release);

            if(enqueued)
            {
                return;
            }

            if constexpr (OverflowPolicy::block_on_full)
            {
                LWLOG_CPU_PAUSE();
            }
            else
            {
                return;
            }
        }
    }

    template<std::size_t Capacity, typename T, typename OverflowPolicy, typename ConcurrencyModelPolicy>
    template<std::size_t BatchSize, typename Fn>
    bool bounded_queue<Capacity, T, OverflowPolicy, ConcurrencyModelPolicy>::try_consume_batch(Fn&& fn)
    {
        static_assert(BatchSize > 0);

        std::size_t read_index{ m_read_index.load(std::memory_order_relaxed) };

        if (m_cached_write_index == read_index)
        {
            m_cached_write_index = m_write_index.load(std::memory_order_acquire);

            if (m_cached_write_index == read_index)
            {
                return false;
            }
        }

        const auto available_items{ m_cached_write_index - read_index };
        const auto count{ (std::min)(BatchSize, available_items) };

        for (std::size_t i = 0; i < count; ++i)
        {
            const T& item{ *m_storage.ptr_at(read_index) };
            fn(item);

            m_storage.destroy_at(read_index);

            ++read_index;
        }

        m_read_index.store(read_index, std::memory_order_release);

        return true;
    }

    template<std::size_t Capacity, typename T, typename OverflowPolicy, typename ConcurrencyModelPolicy>
    bool bounded_queue<Capacity, T, OverflowPolicy, ConcurrencyModelPolicy>::is_empty() const
    {
        return m_read_index.load(std::memory_order_relaxed) == m_write_index.load(std::memory_order_acquire);
    }
}