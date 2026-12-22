#include "clock_platform.h"

#if (defined(_M_X64) || defined(__x86_64__)) && !defined(_M_ARM64EC)

#ifdef _MSC_VER
    #include <intrin.h>
    #include <immintrin.h>
#else
    #include <cpuid.h>
    #include <x86intrin.h>
#endif

#ifdef __linux__
    #include <asm/prctl.h>
    #include <sys/prctl.h>
    #include <sys/syscall.h>
    #include <unistd.h>
#endif

namespace lwlog::details::os::clock_platform
{
    static bool can_access_tsc_and_cpuid()
    {
        #ifdef __linux__
            int tsc_access_mode{};

            if (::prctl(PR_GET_TSC, &tsc_access_mode, 0UL, 0UL, 0UL) != 0)
            {
                return false;
            }

            return tsc_access_mode == PR_TSC_ENABLE && ::syscall(SYS_arch_prctl, ARCH_GET_CPUID, 0UL) == 1;
        #else
            return true;
        #endif
    }

    static unsigned read_cpuid_edx(unsigned leaf)
    {
        #ifdef _MSC_VER
            constexpr unsigned extended_leaf_bit{ 0x80000000U };
            constexpr int eax_index{ 0 };
            constexpr int edx_index{ 3 };

            const unsigned limit_leaf{ leaf & extended_leaf_bit };

            int registers[4]{};

            __cpuid(registers, static_cast<int>(limit_leaf));

            if (leaf > static_cast<unsigned>(registers[eax_index]))
            {
                return 0;
            }

            __cpuid(registers, static_cast<int>(leaf));

            return static_cast<unsigned>(registers[edx_index]);
        #else
            unsigned eax{}, ebx{}, ecx{}, edx{};

            if (!__get_cpuid(leaf, &eax, &ebx, &ecx, &edx))
            {
                return 0;
            }

            return edx;
        #endif
    }

    bool supports_invariant_tsc()
    {
        constexpr unsigned processor_features_leaf{ 0x00000001U };
        constexpr unsigned power_management_leaf{ 0x80000007U };

        constexpr unsigned tsc_mask{ 1U << 4 };
        constexpr unsigned invariant_tsc_mask{ 1U << 8 };

        if (!can_access_tsc_and_cpuid())
        {
            return false;
        }

        return (read_cpuid_edx(processor_features_leaf) & tsc_mask) != 0 
            && (read_cpuid_edx(power_management_leaf) & invariant_tsc_mask) != 0;
    }

    std::uint64_t read_tsc()
    {
        return __rdtsc();
    }

    std::uint64_t read_fenced_tsc()
    {
        _mm_lfence();
        const auto ticks{ __rdtsc() };
        _mm_lfence();

        return ticks;
    }
}
#else
namespace lwlog::details::os::clock_platform
{
    bool supports_invariant_tsc()
    {
        return false;
    }

    std::uint64_t read_tsc()
    {
        return 0;
    }

    std::uint64_t read_fenced_tsc()
    {
        return 0;
    }
}
#endif

namespace lwlog::details::os::clock_platform
{
#ifdef _WIN32
    double ns_per_wall_tick()
    {
        return 100.0;
    }

    std::uint64_t read_wall_ticks()
    {
        const auto file_time{ time_point::query_system_timestamp().file_time };

        return (std::uint64_t{ file_time.dwHighDateTime } << 32) | file_time.dwLowDateTime;
    }

    system_timestamp from_wall_ticks(std::uint64_t wall_ticks)
    {
        return { static_cast<std::uint32_t>(wall_ticks), static_cast<std::uint32_t>(wall_ticks >> 32) };
    }

#else
    double ns_per_wall_tick()
    {
        return 1.0;
    }

    std::uint64_t read_wall_ticks()
    {
        return time_point::query_system_timestamp().unix_nanoseconds;
    }

    system_timestamp from_wall_ticks(std::uint64_t wall_ticks)
    {
        return { wall_ticks };
    }
#endif
}