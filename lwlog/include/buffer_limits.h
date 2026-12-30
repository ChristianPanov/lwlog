#pragma once

#include <cstddef>

namespace lwlog
{
	template<std::size_t Limit> struct pattern_limit	{ static constexpr std::size_t Value{ Limit }; };
	template<std::size_t Limit> struct message_limit	{ static constexpr std::size_t Value{ Limit }; };
	template<std::size_t Limit> struct argument_limit	{ static constexpr std::size_t Value{ Limit }; };

	template<typename PatternLimit, typename MessageLimit, typename ArgumentLimit> 
	struct memory_buffer_limits
	{
		static_assert(std::is_same_v<PatternLimit, pattern_limit<PatternLimit::Value>>,
			"PatternLimit must be of type pattern_limit.");
		static_assert(std::is_same_v<MessageLimit, message_limit<MessageLimit::Value>>,
			"MessageLimit must be of type message_limit.");
		static_assert(std::is_same_v<ArgumentLimit, argument_limit<ArgumentLimit::Value>>,
			"ArgumentLimit must be of type argument_limit.");

		static constexpr std::size_t pattern{ PatternLimit::Value };
		static constexpr std::size_t message{ MessageLimit::Value };
		static constexpr std::size_t argument{ ArgumentLimit::Value };
		static constexpr std::size_t conversion{ 64 };
	};

	using default_pattern_limit = pattern_limit<256>;
	using default_message_limit = message_limit<128>;
	using default_argument_limit = argument_limit<256>;

	using default_memory_buffer_limits = memory_buffer_limits<
		default_pattern_limit,
		default_message_limit,
		default_argument_limit
	>;
}