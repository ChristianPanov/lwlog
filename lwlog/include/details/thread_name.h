#pragma once

#include <string_view>

namespace lwlog::details
{
    inline thread_local std::string_view thread_name;
}

namespace lwlog
{
    inline void set_thread_name(std::string_view name)
    {
        details::thread_name = name;
    }

    inline std::string_view get_thread_name()
    {
        return details::thread_name;
    }
}