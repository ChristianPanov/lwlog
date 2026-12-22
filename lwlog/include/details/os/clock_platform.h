#pragma once

#include "time_point.h"

namespace lwlog::details::os::clock_platform
{
    bool supports_invariant_tsc();

    std::uint64_t read_tsc();
    std::uint64_t read_fenced_tsc();

    double ns_per_wall_tick();

    std::uint64_t read_wall_ticks();
    system_timestamp from_wall_ticks(std::uint64_t wall_ticks);
}