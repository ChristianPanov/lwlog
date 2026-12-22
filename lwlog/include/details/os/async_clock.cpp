#include "async_clock.h"

#include <chrono>
#include <cmath>
#include <limits>
#include <thread>

namespace lwlog::details::os
{
    static std::uint64_t read_steady_nanoseconds()
    {
        const auto elapsed{ std::chrono::steady_clock::now().time_since_epoch() };

        return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count());
    }

    async_clock::async_clock()
        : m_config{ async_clock::configure(m_anchor) }
    {}

    bool async_clock::uses_tsc() const
    {
        return m_config.refresh_interval_ticks != 0;
    }

    async_timestamp async_clock::capture() const
    {
        return { this->uses_tsc() ? clock_platform::read_tsc() : clock_platform::read_wall_ticks() };
    }

    async_clock::sample async_clock::measure(clock_reader read_clock)
    {
        constexpr std::uint64_t max_interval_ticks{ 100'000 };

        sample best{};
        auto min_interval{ max_interval_ticks + 1 };

        for (int attempt = 0; attempt < 16; ++attempt)
        {
            const auto before{ clock_platform::read_fenced_tsc() };
            const auto reference{ read_clock() };
            const auto after{ clock_platform::read_fenced_tsc() };

            if (reference == 0 || after < before)
            {
                continue;
            }

            const auto interval{ after - before };
            if (interval < min_interval)
            {
                min_interval = interval;
                best = { before + interval / 2, reference };
            }
        }

        return best;
    }

    double async_clock::calibrate()
    {
        const auto first{ async_clock::measure(read_steady_nanoseconds) };

        std::this_thread::sleep_for(std::chrono::milliseconds(20));

        const auto middle{ async_clock::measure(read_steady_nanoseconds) };

        std::this_thread::sleep_for(std::chrono::milliseconds(20));

        const auto last{ async_clock::measure(read_steady_nanoseconds) };

        if (first.tsc_ticks == 0 ||
            first.tsc_ticks >= middle.tsc_ticks ||
            middle.tsc_ticks >= last.tsc_ticks ||
            first.reference_ticks >= middle.reference_ticks ||
            middle.reference_ticks >= last.reference_ticks)
        {
            return 0.0;
        }

        const auto nanoseconds_per_tick = [](sample start, sample end)
            {
                return static_cast<double>(end.reference_ticks - start.reference_ticks)
                    / static_cast<double>(end.tsc_ticks - start.tsc_ticks);
            };

        const double first_rate{ nanoseconds_per_tick(first, middle) };
        const double second_rate{ nanoseconds_per_tick(middle, last) };
        const double ns_per_tsc_tick{ nanoseconds_per_tick(first, last) };
        const double ratio{ first_rate / second_rate };

        if (std::abs(ratio - 1.0) > 0.001 || ns_per_tsc_tick < 0.05 || ns_per_tsc_tick > 100.0)
        {
            return 0.0;
        }

        return ns_per_tsc_tick;
    }

    async_clock::configuration async_clock::configure(sample& initial_anchor)
    {
        using namespace std::chrono_literals;

        constexpr std::chrono::nanoseconds refresh_interval{ 250ms };

        if (!clock_platform::supports_invariant_tsc())
        {
            return {};
        }

        static const double nanoseconds_per_tsc_tick{ async_clock::calibrate() };
        if (nanoseconds_per_tsc_tick == 0.0)
        {
            return {};
        }

        initial_anchor = async_clock::measure(clock_platform::read_wall_ticks);
        if (initial_anchor.tsc_ticks == 0)
        {
            return {};
        }

        return {
            nanoseconds_per_tsc_tick / clock_platform::ns_per_wall_tick(),
            static_cast<std::uint64_t>(refresh_interval.count() / nanoseconds_per_tsc_tick)
        };
    }

    void async_clock::refresh_if_due(std::uint64_t event_ticks)
    {
        if (event_ticks < m_last_refresh_ticks ||
            event_ticks - m_last_refresh_ticks < m_config.refresh_interval_ticks)
        {
            return;
        }

        m_last_refresh_ticks = event_ticks;

        const auto next_anchor{ async_clock::measure(clock_platform::read_wall_ticks) };
        if (next_anchor.tsc_ticks != 0)
        {
            m_anchor = next_anchor;
            m_last_refresh_ticks = next_anchor.tsc_ticks;
        }
    }

    system_timestamp async_clock::to_system_timestamp(async_timestamp timestamp)
    {
        if (!this->uses_tsc())
        {
            return clock_platform::from_wall_ticks(timestamp.value);
        }

        const auto event_ticks{ timestamp.value };

        this->refresh_if_due(event_ticks);

        const bool precedes_anchor{ event_ticks < m_anchor.tsc_ticks };
        const auto tsc_delta{ precedes_anchor ? m_anchor.tsc_ticks - event_ticks : event_ticks - m_anchor.tsc_ticks };
        const double wall_delta{ static_cast<double>(tsc_delta) * m_config.wall_ticks_per_tsc_tick };

        if (wall_delta >= 0x1p64)
        {
            return time_point::query_system_timestamp();
        }

        const auto offset{ static_cast<std::uint64_t>(wall_delta + 0.5) };
        const auto wall_ticks{ m_anchor.reference_ticks };

        if (precedes_anchor ? offset > wall_ticks : offset > (std::numeric_limits<std::uint64_t>::max)() - wall_ticks)
        {
            return time_point::query_system_timestamp();
        }

        return clock_platform::from_wall_ticks(precedes_anchor ? wall_ticks - offset : wall_ticks + offset);
    }
}