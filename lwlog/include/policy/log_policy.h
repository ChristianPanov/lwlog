#pragma once

#include "level.h"
#include "sinks/sink.h"
#include "details/bounded_queue/bounded_queue.h"
#include "details/bounded_queue/producer_queues.h"
#include "details/source_meta.h"
#include "details/topic_registry.h"
#include "details/adaptive_waiter.h"
#include "details/os/async_clock.h"

#include "details/argument_formatter/argument_buffer.h"
#include "details/argument_formatter/argument_format.h"

namespace lwlog
{
	inline constexpr std::uint64_t default_thread_affinity{ 0xFFFFFFFFFFFFFFFF };
	inline constexpr std::size_t default_async_queue_size{ 256 };

	struct synchronous_policy
	{
		template<typename BufferLimits, typename ThreadingPolicy>
		struct backend
		{
			details::memory_buffer<BufferLimits::message> message_buffer;

			std::vector<sink_ptr> sink_storage;
			details::topic_registry topics;
		};

		template<typename BufferLimits, typename ThreadingPolicy>
		static void init(backend<BufferLimits, ThreadingPolicy>&) {}

		template<typename BufferLimits, typename ThreadingPolicy, typename... Args>
		static void log(backend<BufferLimits, ThreadingPolicy>& backend, std::string_view message,
			level log_level, const details::source_meta& meta, Args&&... args);

		template<typename BufferLimits, typename ThreadingPolicy>
		static void log(backend<BufferLimits, ThreadingPolicy>& backend, std::string_view message);
	};

	template<
		typename OverflowPolicy	= block_overflow_policy,
		std::size_t Capacity = default_async_queue_size,
		std::uint64_t ThreadAffinity = default_thread_affinity
	> 
	struct asynchronous_policy
	{
		template<typename BufferLimits, typename ThreadingPolicy>
		struct backend
		{
			struct queue_item;
			using queue_type = details::bounded_queue<Capacity, queue_item, OverflowPolicy>;

			~backend();

			details::memory_buffer<BufferLimits::message> message_buffer;

			std::vector<sink_ptr> sink_storage;
			details::topic_registry topics;

			details::os::async_clock clock;
			details::os::execution_context execution_context;

			std::atomic_bool shutdown;
			std::thread worker_thread;

			std::conditional_t<
				std::is_same_v<ThreadingPolicy, single_threaded_policy>,
				queue_type,
                details::producer_queues<queue_type>
			> queue;
		};

		template<typename BufferLimits, typename ThreadingPolicy>
		using queue_item_t = typename asynchronous_policy<OverflowPolicy, Capacity, ThreadAffinity>::
			backend<BufferLimits, ThreadingPolicy>::queue_item;

		template<typename BufferLimits, typename ThreadingPolicy>
		static void init(backend<BufferLimits, ThreadingPolicy>& backend);

		template<typename BufferLimits, typename ThreadingPolicy, typename... Args>
		static void log(backend<BufferLimits, ThreadingPolicy>& backend, std::string_view message,
			level log_level, const details::source_meta& meta, Args&&... args);

		template<typename BufferLimits, typename ThreadingPolicy>
		static void log(backend<BufferLimits, ThreadingPolicy>& backend, std::string_view message);

	private:		
		template<typename BufferLimits, typename ThreadingPolicy>
		static void process_item(backend<BufferLimits, ThreadingPolicy>& backend, 
			const queue_item_t<BufferLimits, ThreadingPolicy>& item, 
			const details::os::execution_context& execution_context);

		template<typename BufferLimits, typename ThreadingPolicy>
		static bool consume_batch(backend<BufferLimits, ThreadingPolicy>& backend);
	};
}

#include "log_policy_impl.h"