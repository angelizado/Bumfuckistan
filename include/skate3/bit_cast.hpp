#pragma once

#if !defined(__clang__)
#include <bit>
#endif
#include <cstddef>
#include <cstring>
#include <type_traits>

namespace skate3 {

#if defined(__clang__)
template <class To, class From>
constexpr To bit_cast(const From& from) noexcept {
    static_assert(sizeof(To) == sizeof(From));
    static_assert(std::is_trivially_copyable_v<To>);
    static_assert(std::is_trivially_copyable_v<From>);
    return __builtin_bit_cast(To, from);
}
#elif defined(__cpp_lib_bit_cast) && __cpp_lib_bit_cast >= 201806L
template <class To, class From>
constexpr To bit_cast(const From& from) noexcept {
    static_assert(sizeof(To) == sizeof(From));
    static_assert(std::is_trivially_copyable_v<To>);
    static_assert(std::is_trivially_copyable_v<From>);
    return std::bit_cast<To>(from);
}
#else
template <class To, class From>
To bit_cast(const From& from) noexcept {
    static_assert(sizeof(To) == sizeof(From));
    static_assert(std::is_trivially_copyable_v<To>);
    static_assert(std::is_trivially_copyable_v<From>);
    To result;
    std::memcpy(&result, &from, sizeof(result));
    return result;
}
#endif

}
