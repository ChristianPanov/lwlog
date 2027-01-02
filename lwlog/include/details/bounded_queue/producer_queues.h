#pragma once

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <list>
#include <memory>
#include <mutex>
#include <utility>
#include <vector>

#include "details/os/os.h"

namespace lwlog::details
{
    template<typename Queue>
    class producer_queues
    {
        struct producer_channel
        {
            bool can_remove() const;
            
            Queue queue;

            os::execution_context execution_context;

            std::shared_ptr<std::atomic_bool> retirement_flag{
                std::make_shared<std::atomic_bool>(false) 
            };
        };

        struct cache_entry
        {
            std::uint64_t owner_id;
            Queue* queue;

            std::weak_ptr<std::atomic_bool> retirement_flag;
        };

        struct producer_cache
        {
            ~producer_cache();

            void remove_expired();

            std::vector<cache_entry> entries;
        };

    public:
        template<typename... Args>
        void enqueue(Args&&... args);

        template<std::size_t BatchSize, typename Fn>
        bool try_consume_batch(Fn&& consume);

    private:
        Queue& get_producer_queue();
        Queue& register_producer(producer_cache& cache);

        void activate_pending();

    private:
        inline static std::atomic<std::uint64_t> s_next_id{ 0 };

        const std::uint64_t m_id{ s_next_id.fetch_add(1, std::memory_order_relaxed) };

        std::list<producer_channel> m_active;
        std::list<producer_channel> m_pending;

        std::mutex m_registration_mutex;

        std::atomic_bool m_has_pending{ false };
    };
}

#include "producer_queues_impl.h"