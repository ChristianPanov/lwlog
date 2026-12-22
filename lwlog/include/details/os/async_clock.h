#pragma once

#include <cstdint>

#include "clock_platform.h"

namespace lwlog::details::os
{
    struct async_timestamp
    {
        std::uint64_t value{};
    };

    class async_clock
    {
    public:
        async_clock();

    public:
        bool uses_tsc() const;
        async_timestamp capture() const;
        system_timestamp to_system_timestamp(async_timestamp timestamp);

    private:
        using clock_reader = std::uint64_t(*)();

        struct sample
        {
            std::uint64_t tsc_ticks{};
            std::uint64_t reference_ticks{};
        };

        struct configuration
        {
            double wall_ticks_per_tsc_tick{};
            std::uint64_t refresh_interval_ticks{};
        };

        static sample measure(clock_reader read_clock);
        static double calibrate();
        static configuration configure(sample& initial_anchor);

        void refresh_if_due(std::uint64_t event_ticks);

    private:
        sample m_anchor;
        const configuration m_config;

        std::uint64_t m_last_refresh_ticks{ m_anchor.tsc_ticks };
    };
}