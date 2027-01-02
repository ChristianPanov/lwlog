#include "log_policy.h"
#pragma once

namespace lwlog
{
    template<typename BufferLimits, typename ThreadingPolicy, typename... Args>
    void synchronous_policy::log(backend<BufferLimits, ThreadingPolicy>& backend,
        std::string_view message, level log_level, const details::source_meta& meta, Args&&... args)
    {
        if constexpr (sizeof...(args) != 0)
        {
            backend.message_buffer.reset();

            details::log_args::captured_args<BufferLimits> captured_args;
            captured_args.capture(std::forward<Args>(args)...);

            details::fmt::format_args_typed<BufferLimits>(backend.message_buffer, message,
                captured_args, captured_args.count());

            message = backend.message_buffer.data();
        }

        const details::record record{ message, log_level, meta, backend.topics, backend.topics.topic_index() };

        for (const auto& sink : backend.sink_storage)
        {
            if (sink->should_sink(log_level))
            {
                sink->sink_it(record);
            }
        }
    }

    template<typename BufferLimits, typename ThreadingPolicy>
    void synchronous_policy::log(backend<BufferLimits, ThreadingPolicy>& backend, std::string_view message)
    {
        for (const auto& sink : backend.sink_storage)
        {
            sink->sink_it(message);
        }
    }

    template<typename OverflowPolicy, std::size_t Capacity, std::uint64_t ThreadAffinity>
    template<typename BufferLimits, typename ThreadingPolicy>
    struct asynchronous_policy<OverflowPolicy, Capacity, ThreadAffinity>::backend<
        BufferLimits, ThreadingPolicy>::queue_item
    {
        queue_item() = default;
        template<typename... Args>
        queue_item(const details::source_meta& meta, std::string_view message, level log_level,
            std::uint8_t topic_index, details::os::async_timestamp timestamp, Args&&... args);

        details::source_meta meta;
        std::string_view message;
        level log_level;

        std::uint8_t topic_index{ 0 };

        details::os::async_timestamp timestamp;

        details::log_args::captured_args<BufferLimits> captured_args;
    };

    template<typename OverflowPolicy, std::size_t Capacity, std::uint64_t ThreadAffinity>
    template<typename BufferLimits, typename ThreadingPolicy>
    template<typename... Args>
    asynchronous_policy<OverflowPolicy, Capacity, ThreadAffinity>::backend<
        BufferLimits, ThreadingPolicy>::queue_item::queue_item(const details::source_meta& meta, 
            std::string_view message, level log_level, std::uint8_t topic_index, 
            details::os::async_timestamp timestamp, Args&&... args)
        : meta{ meta }
        , message{ message }
        , log_level{ log_level }
        , topic_index{ topic_index }
        , timestamp{ timestamp }
    {
        captured_args.capture(std::forward<Args>(args)...);
    }

    template<typename OverflowPolicy, std::size_t Capacity, std::uint64_t ThreadAffinity>
    template<typename BufferLimits, typename ThreadingPolicy>
    void asynchronous_policy<OverflowPolicy, Capacity, ThreadAffinity>::process_item(
        backend<BufferLimits, ThreadingPolicy>& backend, const queue_item_t<BufferLimits, ThreadingPolicy>& item, 
        const details::os::execution_context& execution_context)
    {
        std::string_view message{ item.message };
        const auto arg_count{ item.captured_args.count() };

        if (arg_count != 0)
        {
            backend.message_buffer.reset();
            details::fmt::format_args_typed<BufferLimits>(backend.message_buffer, message, item.captured_args, arg_count);

            message = backend.message_buffer.data();
        }

        if (item.meta.is_initialized())
        {
            const details::record record{ message, item.log_level, item.meta, backend.topics, item.topic_index, 
                backend.clock.to_system_timestamp(item.timestamp), execution_context };

            for (const auto& sink : backend.sink_storage)
            {
                if (sink->should_sink(item.log_level))
                {
                    sink->sink_it(record);
                }
            }
        }
        else
        {
            for (const auto& sink : backend.sink_storage)
            {
                sink->sink_it(message);
            }
        }
    }

    template<typename OverflowPolicy, std::size_t Capacity, std::uint64_t ThreadAffinity>
    template<typename BufferLimits, typename ThreadingPolicy>
    bool asynchronous_policy<OverflowPolicy, Capacity, ThreadAffinity>::consume_batch(backend<BufferLimits, ThreadingPolicy>& backend)
    {
        if constexpr (std::is_same_v<ThreadingPolicy, single_threaded_policy>)
        {
            return backend.queue.template try_consume_batch<8>(
                [&backend](const auto& item)
                {
                    asynchronous_policy::process_item(backend, item, backend.execution_context);
                });
        }
        else
        {
            return backend.queue.template try_consume_batch<8>(
                [&backend](const auto& item, const auto& execution_context)
                {
                    asynchronous_policy::process_item(backend, item, execution_context);
                });
        }
    }

    template<typename OverflowPolicy, std::size_t Capacity, std::uint64_t ThreadAffinity>
    template<typename BufferLimits, typename ThreadingPolicy>
    void asynchronous_policy<OverflowPolicy, Capacity, ThreadAffinity>::init(backend<BufferLimits, ThreadingPolicy>& backend)
    {
        backend.shutdown.store(false, std::memory_order_relaxed);

        backend.worker_thread = std::thread([&backend]() 
            {
                if constexpr (ThreadAffinity != default_thread_affinity)
                {
                    details::os::set_thread_affinity(ThreadAffinity);
                }

                details::adaptive_waiter<4000, 10000> adaptive_waiter;

                for (;;)
                {
                    const bool stopping{ backend.shutdown.load(std::memory_order_acquire) };

                    if (asynchronous_policy::consume_batch(backend))
                    {
                        adaptive_waiter.reset();
                    }
                    else if (stopping)
                    {
                        break;
                    }
                    else
                    {
                        adaptive_waiter.wait();
                    }
                }
            });
    }

    template<typename OverflowPolicy, std::size_t Capacity, std::uint64_t ThreadAffinity>
    template<typename BufferLimits, typename ThreadingPolicy, typename... Args>
    void asynchronous_policy<OverflowPolicy, Capacity, ThreadAffinity>::log(backend<BufferLimits, ThreadingPolicy>& backend, 
        std::string_view message, level log_level, const details::source_meta& meta, Args&&... args)
    {
        const auto timestamp{ backend.clock.capture() };

        backend.queue.enqueue(meta, message, log_level, backend.topics.topic_index(), timestamp, std::forward<Args>(args)...);
    }

    template<typename OverflowPolicy, std::size_t Capacity, std::uint64_t ThreadAffinity>
    template<typename BufferLimits, typename ThreadingPolicy>
    void asynchronous_policy<OverflowPolicy, Capacity, ThreadAffinity>::log(
        backend<BufferLimits, ThreadingPolicy>& backend, std::string_view message)
    {
        backend.queue.enqueue(details::source_meta{}, message, level{}, std::uint8_t{}, details::os::async_timestamp{});
    }

    template<typename OverflowPolicy, std::size_t Capacity, std::uint64_t ThreadAffinity>
    template<typename BufferLimits, typename ThreadingPolicy>
    asynchronous_policy<OverflowPolicy, Capacity, ThreadAffinity>::backend<BufferLimits, ThreadingPolicy>::~backend()
    {
        shutdown.store(true, std::memory_order_release);

        if (worker_thread.joinable())
        {
            worker_thread.join();
        }
    }
}