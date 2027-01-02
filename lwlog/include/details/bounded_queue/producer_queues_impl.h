#pragma once

#include "producer_queues.h"

namespace lwlog::details
{
    template<typename Queue>
    bool producer_queues<Queue>::producer_channel::can_remove() const
    {
        return retirement_flag->load(std::memory_order_acquire) && queue.is_empty();
    }

    template<typename Queue>
    producer_queues<Queue>::producer_cache::~producer_cache()
    {
        for (const auto& entry : entries)
        {
            if (auto flag = entry.retirement_flag.lock())
            {
                flag->store(true, std::memory_order_release);
            }
        }
    }

    template<typename Queue>
    void producer_queues<Queue>::producer_cache::remove_expired()
    {
        const auto is_expired{ 
            [](const auto& entry) 
            {
                return entry.retirement_flag.expired();
            } 
        };

        entries.erase(std::remove_if(entries.begin(), entries.end(), is_expired), entries.end());
    }

    template<typename Queue>
    template<typename... Args>
    void producer_queues<Queue>::enqueue(Args&&... args)
    {
        this->get_producer_queue().enqueue(std::forward<Args>(args)...);
    }

    template<typename Queue>
    Queue& producer_queues<Queue>::get_producer_queue()
    {
        thread_local producer_cache cache;

        for (const auto& entry : cache.entries)
        {
            if (entry.owner_id == m_id)
            {
                return *entry.queue;
            }
        }

        return this->register_producer(cache);
    }

    template<typename Queue>
    Queue& producer_queues<Queue>::register_producer(producer_cache& cache)
    {
        cache.remove_expired();

        std::list<producer_channel> new_channel;
        auto& channel{ new_channel.emplace_back() };

        std::lock_guard lock{ m_registration_mutex };

        cache.entries.push_back({ m_id, &channel.queue, channel.retirement_flag });

        m_pending.splice(m_pending.end(), new_channel);
        m_has_pending.store(true, std::memory_order_release);

        return channel.queue;
    }

    template<typename Queue>
    void producer_queues<Queue>::activate_pending()
    {
        std::lock_guard lock{ m_registration_mutex };

        m_active.splice(m_active.end(), m_pending);

        m_has_pending.store(false, std::memory_order_relaxed);
    }

    template<typename Queue>
    template<std::size_t BatchSize, typename Fn>
    bool producer_queues<Queue>::try_consume_batch(Fn&& consume)
    {
        if (m_has_pending.load(std::memory_order_acquire))
        {
           this->activate_pending();
        }

        bool consumed{ false };

        for (auto it = m_active.begin(); it != m_active.end();)
        {
            const auto consume_item{
                [&consume, &it](const auto& item)
                {
                    consume(item, it->execution_context);
                }
            };

            if (it->queue.template try_consume_batch<BatchSize>(consume_item))
            {
                consumed = true;
            }

            if (it->can_remove())
            {
                it = m_active.erase(it);
            }
            else
            {
                ++it;
            }
        }

        return consumed;
    }
}