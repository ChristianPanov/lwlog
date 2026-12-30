#pragma once

namespace lwlog
{
    struct block_overflow_policy        { static constexpr bool block_on_full{ true };  };
    struct discard_new_overflow_policy  { static constexpr bool block_on_full{ false }; };
}