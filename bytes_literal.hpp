#pragma once

// The MIT License
// Copyright 2023 funanz <granz.fisherman@gmail.com>
// https://opensource.org/licenses/MIT

#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>

namespace bytes_literals {
    namespace impl {
        constexpr std::uint8_t hex_to_num(char c) {
            if ('0' <= c && c <= '9')
                return c - '0';
            else if ('a' <= c && c <= 'f')
                return c - 'a' + 10;
            else if ('A' <= c && c <= 'F')
                return c - 'A' + 10;
            else
                throw std::invalid_argument(
                    "invalid hex character [0-9a-fA-F]"
                );
        }

        template <class InIter, class OutIter>
        constexpr void hex_to_bytes(
            InIter s_first,
            InIter s_last,
            OutIter o_first,
            OutIter o_last,
            bool ignore_quote
        ) {
            auto s = s_first;
            auto o = o_first;
            int high = 1;
            while (s != s_last && o != o_last) {
                auto c = *s++;
                if (ignore_quote && c == '\'')
                    continue;

                auto n = hex_to_num(c);
                if (high)
                    *o = n << 4;
                else
                    *o++ |= n;
                high ^= 1;
            }
        }

        template <class Array, class InIter>
        constexpr auto hex_to_bytes(
            InIter first,
            InIter last,
            bool ignore_quote
        ) {
            Array a;
            hex_to_bytes(first, last, a.begin(), a.end(), ignore_quote);
            return a;
        }

        template <class T, std::size_t N>
        constexpr auto to_bytes(const char (&s)[N]) {
            constexpr auto len = N - 1;
            static_assert(len % 2 == 0, "missing low byte");

            using result_type = std::array<T, len / 2>;
            return hex_to_bytes<result_type>(s, s + len, false);
        }
    } // namespace impl

    template <std::size_t N>
    [[nodiscard]]
    constexpr auto to_bytes(const char (&s)[N]) {
        return impl::to_bytes<std::uint8_t>(s);
    }

    template <std::size_t N>
    [[nodiscard]]
    constexpr auto to_sbytes(const char (&s)[N]) {
        return impl::to_bytes<std::int8_t>(s);
    }
}
