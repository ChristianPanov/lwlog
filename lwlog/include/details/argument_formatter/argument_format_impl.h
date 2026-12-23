#pragma once

#include "argument_format.h"

namespace lwlog::details::fmt
{
    template<typename BufferLimits, std::size_t Capacity>
    void format_next_arg(memory_buffer<BufferLimits::message>& out, 
        const log_args::argument_buffer<Capacity>& args, std::size_t& cursor)
    {
        switch (args.decode_type(cursor))
        {
        case log_args::argument_type::boolean:
        {
            const bool value{ args.template decode_scalar<bool>(cursor) };
            out.append(value ? "true" : "false", value ? 4 : 5);
            break;
        }
        case log_args::argument_type::character:
        {
            out.append(args.template decode_scalar<char>(cursor));
            break;
        }
        case log_args::argument_type::int8:
        {
            const std::int8_t value{ args.template decode_scalar<std::int8_t>(cursor) };
            out.append_number(value);
            break;
        }
        case log_args::argument_type::int16:
        {
            const std::int16_t value{ args.template decode_scalar<std::int16_t>(cursor) };
            out.append_number(value);
            break;
        }
        case log_args::argument_type::int32:
        {
            const std::int32_t value{ args.template decode_scalar<std::int32_t>(cursor) };
            out.append_number(value);
            break;
        }
        case log_args::argument_type::int64:
        {
            const std::int64_t value{ args.template decode_scalar<std::int64_t>(cursor) };
            out.append_number(value);
            break;
        }
        case log_args::argument_type::uint8:
        {
            const std::uint8_t value{ args.template decode_scalar<std::uint8_t>(cursor) };
            out.append_number(value);
            break;
        }
        case log_args::argument_type::uint16:
        {
            const std::uint16_t value{ args.template decode_scalar<std::uint16_t>(cursor) };
            out.append_number(value);
            break;
        }
        case log_args::argument_type::uint32:
        {
            const std::uint32_t value{ args.template decode_scalar<std::uint32_t>(cursor) };
            out.append_number(value);
            break;
        }
        case log_args::argument_type::uint64:
        {
            const std::uint64_t value{ args.template decode_scalar<std::uint64_t>(cursor) };
            out.append_number(value);
            break;
        }
        case log_args::argument_type::f32:
        {
            const float value{ args.template decode_scalar<float>(cursor) };
            out.append_number(value);
            break;
        }
        case log_args::argument_type::f64:
        {
            const double value{ args.template decode_scalar<double>(cursor) };
            out.append_number(value);
            break;
        }
        case log_args::argument_type::string:
        {
            std::string_view value{ args.decode_string(cursor) };
            out.append(value);
            break;
        }
        }
    }

    template<typename BufferLimits, std::size_t Capacity>
    void format_args_typed(memory_buffer<BufferLimits::message>& out, std::string_view fmt, 
        const log_args::argument_buffer<Capacity>& args, std::uint8_t arg_count)
    {
        std::size_t cursor{ 0 };
        std::uint8_t consumed{ 0 };

        std::size_t pos{ 0 };
        std::size_t last{ 0 };

        while (pos + 1 < fmt.size())
        {
            if (fmt[pos] == '{' && fmt[pos + 1] == '}')
            {
                if (pos > last)
                {
                    out.append(fmt.data() + last, pos - last);
                }

                if (consumed < arg_count)
                {
                    format_next_arg<BufferLimits>(out, args, cursor);
                    ++consumed;
                }
                else
                {
                    out.append("{}", 2);
                }

                pos += 2;
                last = pos;
                continue;
            }
            ++pos;
        }

        if (last < fmt.size())
        {
            out.append(fmt.data() + last, fmt.size() - last);
        }
    }
}