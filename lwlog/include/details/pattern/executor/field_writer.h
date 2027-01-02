#pragma once

#include <string_view>

#include "details/pattern/pattern_instruction.h"
#include "details/record.h"
#include "level.h"

namespace lwlog::details::pattern_executor
{
	inline constexpr std::size_t custom_field_capacity{ 64 };

	template<typename BufferLimits>
	void write_custom_field(pattern_context<BufferLimits>& ctx, const custom_field& field)
	{
		ctx.out.template append_formatted<custom_field_capacity>(
			[&field](char* dst, std::size_t capacity)
			{
				return field.format_fn(field.value, dst, capacity);
			});
	}

	template<std::size_t Width, typename Buffer>
	void write_fixed_digits(Buffer& out, std::size_t value)
	{
		out.template append_fixed<Width>([value](char* dst)
			{
				os::datetime::timestamp_builder(dst)
					.template append<Width>(value);
			});
	}

	template<typename BufferLimits>
	void write_field(pattern_context<BufferLimits>& ctx, pattern_bytecode::builtin_field field)
	{
		const auto& record{ ctx.log_record };
		const auto& time_point{ record.time_point };
		auto& out{ ctx.out };

		switch (field)
		{
		case pattern_bytecode::builtin_field::level:
		{
            out.append(level_details::to_string(record.log_level));
			break;
		}
		case pattern_bytecode::builtin_field::message:
		{
			out.append(record.message);
			break;
		}
		case pattern_bytecode::builtin_field::thread_id:
		{
            out.append_number(record.execution_context.thread_id);
			break;
		}
        case pattern_bytecode::builtin_field::thread_name:
        {
            out.append(record.execution_context.thread_name);
            break;
        }
		case pattern_bytecode::builtin_field::process_id:
		{
			out.append_number(record.execution_context.process_id);
			break;
		}
		case pattern_bytecode::builtin_field::line:
		{
			out.append_number(record.meta.line());
			break;
		}
		case pattern_bytecode::builtin_field::file:
		{
            out.append(record.meta.file_name());
            break;
		}
		case pattern_bytecode::builtin_field::path:
		{
			out.append(record.meta.file_path());
			break;
		}
		case pattern_bytecode::builtin_field::function:
		{
            out.append(record.meta.function_name());
            break;
		}
		case pattern_bytecode::builtin_field::topic:
		{
			out.append(record.topics.topic(record.topic_index));
			break;
		}
		case pattern_bytecode::builtin_field::full_topic:
		{
			out.append(record.topics.full_topic(record.topic_index));
			break;
		}
		case pattern_bytecode::builtin_field::date:
		{
			out.template append_fixed<10>([&time_point](char* dst) 
				{
					os::datetime::timestamp_builder(dst)
						.template append<4>(time_point.year)
						.separate('-')
						.template append<2>(time_point.month)
						.separate('-')
						.template append<2>(time_point.day);
				});
			break;
		}
		case pattern_bytecode::builtin_field::date_short:
		{
			out.template append_fixed<8>([&time_point](char* dst) 
				{
					os::datetime::timestamp_builder(dst)
						.template append<2>(time_point.month)
						.separate('/')
						.template append<2>(time_point.day)
						.separate('/')
						.template append<2>(time_point.year % 100);
				});
			break;
		}
		case pattern_bytecode::builtin_field::year:
		{
            write_fixed_digits<4>(out, time_point.year);
			break;
		}
		case pattern_bytecode::builtin_field::year_short:
		{
			write_fixed_digits<2>(out, time_point.year % 100);
			break;
		}
		case pattern_bytecode::builtin_field::month:
		{
			write_fixed_digits<2>(out, time_point.month);
			break;
		}
		case pattern_bytecode::builtin_field::month_name:
		{
			out.append(os::datetime::month_name[time_point.month - 1]);
			break;

		}
		case pattern_bytecode::builtin_field::month_name_short:
		{
			out.append(os::datetime::month_name_short[time_point.month - 1]);
			break;
		}
		case pattern_bytecode::builtin_field::day:
		{
			write_fixed_digits<2>(out, time_point.day);
			break;
		}
		case pattern_bytecode::builtin_field::weekday:
		{
			out.append(os::datetime::weekday_name[time_point.weekday]);
			break;
		}
		case pattern_bytecode::builtin_field::weekday_short:
		{
			out.append(os::datetime::weekday_name_short[time_point.weekday]);
			break;
		}
		case pattern_bytecode::builtin_field::time:
		{
			out.template append_fixed<8>([&time_point](char* dst)
				{
					os::datetime::timestamp_builder(dst)
						.template append<2>(time_point.hour)
						.separate(':')
						.template append<2>(time_point.minute)
						.separate(':')
						.template append<2>(time_point.second);
				});
			break;
		}
		case pattern_bytecode::builtin_field::clock_24:
		{
			out.template append_fixed<5>([&time_point](char* dst)
				{
					os::datetime::timestamp_builder(dst)
						.template append<2>(time_point.hour)
						.separate(':')
						.template append<2>(time_point.minute);
				});
			break;
		}
		case pattern_bytecode::builtin_field::clock_12:
		{
			const auto hour_12{ os::datetime::to_12h(time_point.hour) };

			out.template append_fixed<10>([&time_point, &hour_12](char* dst)
				{
					os::datetime::timestamp_builder(dst)
						.template append<2>(hour_12)
						.separate(':')
						.template append<2>(time_point.minute)
						.separate(':')
						.template append<2>(time_point.second)
						.append_ampm(time_point.hour);
				});
			break;
		}
		case pattern_bytecode::builtin_field::ampm:
		{
			const char* const ampm{ (time_point.hour >= 12) ? "pm" : "am" };

            out.append(ampm, 2);

			break;
		}
		case pattern_bytecode::builtin_field::hour_24:
		{
            write_fixed_digits<2>(out, time_point.hour);
			break;
		}
		case pattern_bytecode::builtin_field::hour_12:
		{
			write_fixed_digits<2>(out, os::datetime::to_12h(time_point.hour));
			break;
		}
		case pattern_bytecode::builtin_field::minute:
		{
			write_fixed_digits<2>(out, time_point.minute);
			break;
		}
		case pattern_bytecode::builtin_field::second:
		{
			write_fixed_digits<2>(out, time_point.second);
			break;
		}
		case pattern_bytecode::builtin_field::millisecond:
		{
			write_fixed_digits<3>(out, time_point.millisecond);
			break;
		}
		case pattern_bytecode::builtin_field::microsecond:
		{
			write_fixed_digits<6>(out, time_point.microsecond);
			break;
		}
		case pattern_bytecode::builtin_field::nanosecond:
		{
			write_fixed_digits<9>(out, time_point.nanosecond);
			break;
		}
		}
	}
}