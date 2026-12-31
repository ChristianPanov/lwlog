#pragma once

#include "memory_buffer.h"

namespace lwlog::details
{
    template<std::size_t Capacity>
    memory_buffer<Capacity>::memory_buffer()
        : m_buffer{ m_inline_buffer }
        , m_capacity{ Capacity }
    {}

    template<std::size_t Capacity>
    memory_buffer<Capacity>::~memory_buffer()
    {
        if (m_buffer != m_inline_buffer)
        {
            delete[] m_buffer;
        }
    }

    template<std::size_t Capacity>
    void memory_buffer<Capacity>::grow(std::size_t new_capacity)
    {
        char* const new_buffer{ new char[new_capacity] };

        std::memcpy(new_buffer, m_buffer, m_size);

        if (m_buffer != m_inline_buffer)
        {
            delete[] m_buffer;
        }

        m_buffer = new_buffer;
        m_capacity = new_capacity;
    }

    template<std::size_t Capacity>
    void memory_buffer<Capacity>::ensure_capacity(std::size_t additional_size)
    {
        if (additional_size <= m_capacity - m_size)
        {
            return;
        }

        constexpr auto max_size{ (std::numeric_limits<std::size_t>::max)() };

        if (additional_size > max_size - m_size)
        {
            return;
        }

        const auto required{ m_size + additional_size };
        const auto expanded{ m_capacity > max_size - m_capacity / 2 ? max_size : m_capacity + m_capacity / 2 };

        memory_buffer<Capacity>::grow((std::max)(required, expanded));
    }

    template<std::size_t Capacity>
    void memory_buffer<Capacity>::append(const char* data, std::size_t size)
    {
        memory_buffer<Capacity>::ensure_capacity(size);

        std::memcpy(m_buffer + m_size, data, size);
        m_size += size;
    }

    template<std::size_t Capacity>
    void lwlog::details::memory_buffer<Capacity>::append(std::string_view data)
    {
        memory_buffer::append(data.data(), data.size());
    }

    template<std::size_t Capacity>
    void memory_buffer<Capacity>::append(char ch)
    {
        memory_buffer<Capacity>::ensure_capacity(1);

        m_buffer[m_size++] = ch;
    }

    template<std::size_t Capacity>
    void memory_buffer<Capacity>::append(char ch, std::size_t count)
    {
        memory_buffer<Capacity>::ensure_capacity(count);

        std::memset(m_buffer + m_size, ch, count);
        m_size += count;
    }

    template<std::size_t Capacity>
    template<typename T>
    void memory_buffer<Capacity>::append_number(T value)
    {
        static_assert(std::is_arithmetic_v<T> && !std::is_same_v<T, bool> && !std::is_same_v<T, char>);

        std::to_chars_result result;

        if constexpr (std::is_integral_v<T>)
        {
            constexpr std::size_t max_digits{ std::numeric_limits<T>::digits10 + 1 + std::is_signed_v<T> };
            memory_buffer<Capacity>::ensure_capacity(max_digits);

            result = std::to_chars(m_buffer + m_size, m_buffer + m_capacity, value);
        }
        else if constexpr (std::is_floating_point_v<T>)
        {
            constexpr std::size_t max_chars{ std::numeric_limits<T>::max_digits10 + 8 };
            memory_buffer<Capacity>::ensure_capacity(max_chars);

            result = std::to_chars(m_buffer + m_size, m_buffer + m_capacity, value, std::chars_format::general);
        }

        if (result.ec != std::errc{})
        {
            return;
        }

        m_size = static_cast<std::size_t>(result.ptr - m_buffer);
    }

    template<std::size_t Capacity>
    template<std::size_t Size, typename Fn>
    void memory_buffer<Capacity>::append_fixed(Fn&& write)
    {
        memory_buffer<Capacity>::ensure_capacity(Size);

        write(m_buffer + m_size);

        m_size += Size;
    }

    template<std::size_t Capacity>
    template<std::size_t MaxSize, typename Fn>
    void memory_buffer<Capacity>::append_formatted(Fn&& write)
    {
        memory_buffer<Capacity>::ensure_capacity(MaxSize);

        const std::size_t written{ write(m_buffer + m_size, MaxSize) };

        m_size += written;
    }

    template<std::size_t Capacity>
    void memory_buffer<Capacity>::insert(std::size_t position, char ch, std::size_t count)
    {
        if (count == 0)
        {
            return;
        }

        memory_buffer<Capacity>::ensure_capacity(count);

        std::memmove(m_buffer + position + count, m_buffer + position, m_size - position);
        std::memset(m_buffer + position, ch, count);

        m_size += count;
    }

    template<std::size_t Capacity>
    void memory_buffer<Capacity>::reset()
    {
        m_size = 0;
    }

    template<std::size_t Capacity>
    std::size_t memory_buffer<Capacity>::size() const
    {
        return m_size;
    }

    template<std::size_t Capacity>
    std::string_view memory_buffer<Capacity>::data() const
    {
        return std::string_view{ m_buffer, m_size };
    }

    template<std::size_t Capacity>
    const char* memory_buffer<Capacity>::c_str()
    {
        memory_buffer<Capacity>::ensure_capacity(1);

        m_buffer[m_size] = '\0';

        return m_buffer;
    }

    template<std::size_t Capacity>
    char& memory_buffer<Capacity>::operator[](std::size_t index)
    {
        return m_buffer[index];
    }

    template<std::size_t Capacity>
    const char& memory_buffer<Capacity>::operator[](std::size_t index) const
    {
        return m_buffer[index];
    }

    template<typename T>
    std::size_t convert_to_chars(char* const __restrict buffer, std::size_t buffer_size, const T& value)
    {
        if (buffer_size == 0)
        {
            return 0;
        }

        const std::size_t max_write{ buffer_size - 1 };

        if constexpr (std::is_same_v<T, bool>)
        {
            const char* const str_val{ value ? "true" : "false" };
            std::size_t value_size{ value ? static_cast<std::size_t>(4) : static_cast<std::size_t>(5) };
            if (value_size > max_write)
            {
                value_size = max_write;
            }

            std::memcpy(buffer, str_val, value_size);
            buffer[value_size] = '\0';

            return value_size;
        }
        else if constexpr (std::is_same_v<T, char>)
        {
            buffer[0] = value;
            buffer[1] = '\0';
            return 1;
        }
        else if constexpr (std::is_integral_v<T> && !std::is_same_v<T, bool> && !std::is_same_v<T, char>)
        {
            const auto [ptr, ec] { std::to_chars(buffer, buffer + max_write, value) };
            if (ec != std::errc{})
            {
                buffer[0] = '\0';
                return 0;
            }
            else
            {
                *ptr = '\0';
            }

            return static_cast<std::size_t>(ptr - buffer);
        }
        else if constexpr (std::is_floating_point_v<T>)
        {
            const auto [ptr, ec] { std::to_chars(buffer, buffer + max_write, value, std::chars_format::general) };
            if (ec != std::errc{})
            {
                buffer[0] = '\0';
                return 0;
            }
            else
            {
                *ptr = '\0';
            }

            return static_cast<std::size_t>(ptr - buffer);
        }
        else if constexpr (std::is_same_v<T, std::string_view> ||
            std::is_same_v<T, std::string>)
        {
            std::size_t value_size{ value.size() };
            if (value_size > max_write)
            {
                value_size = max_write;
            }

            std::memcpy(buffer, value.data(), value_size);
            buffer[value_size] = '\0';

            return value_size;
        }
        else if constexpr (std::is_same_v<std::decay_t<T>, const char*> ||
            std::is_same_v<std::decay_t<T>, char*>)
        {
            if (!value)
            {
                buffer[0] = '\0';
                return 0;
            }

            std::size_t value_size{ std::strlen(value) };
            if (value_size > max_write)
            {
                value_size = max_write;
            }

            std::memcpy(buffer, value, value_size);
            buffer[value_size] = '\0';

            return value_size;
        }
    }
}