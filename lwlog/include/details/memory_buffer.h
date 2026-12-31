#pragma once

#include <cstring>
#include <cstddef>
#include <memory>
#include <string>
#include <charconv>
#include <limits>
#include <algorithm>

namespace lwlog::details
{
    template<std::size_t Capacity>
    class memory_buffer
    {
    public:
        memory_buffer();
        ~memory_buffer();

    private:
        void grow(std::size_t new_capacity);
        void ensure_capacity(std::size_t additional_size);

    public:
        void append(const char* data, std::size_t size);
        void append(std::string_view data);
        void append(char ch);
        void append(char ch, std::size_t count);

        template<typename T>
        void append_number(T value);

        template<std::size_t Size, typename Fn>
        void append_fixed(Fn&& write);

        template<std::size_t MaxSize, typename Fn>
        void append_formatted(Fn&& write);

        void insert(std::size_t position, char ch, std::size_t count);

        void reset();

    public:
        std::size_t size() const;
        std::string_view data() const;
        const char* c_str();

    public:
        char& operator[](std::size_t index);
        const char& operator[](std::size_t index) const;

    private:
        char m_inline_buffer[Capacity]{};
        char* m_buffer{ nullptr };

        std::size_t m_size{};
        std::size_t m_capacity{};
    };

    template<typename T>
    std::size_t convert_to_chars(char* const __restrict buffer, std::size_t buffer_size, const T& value);
}

#include "memory_buffer_impl.h"