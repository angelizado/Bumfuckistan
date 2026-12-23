#pragma once

#include <cstdlib>
#include <string_view>

namespace skate3::environment {
template <class Predicate>
inline bool inspect(const char* name, Predicate&& predicate) noexcept {
#if defined(_MSC_VER)
    char* buffer = nullptr;
    std::size_t length = 0;
    const bool found = _dupenv_s(&buffer, &length, name) == 0 && buffer;
    const bool result = found && predicate(std::string_view(buffer));
    std::free(buffer);
    return result;
#else
    const char* buffer = std::getenv(name);
    return buffer && predicate(std::string_view(buffer));
#endif
}

inline bool present(const char* name) noexcept {
    return inspect(name, [](std::string_view) { return true; });
}

inline bool equals(const char* name, std::string_view expected) noexcept {
    return inspect(name, [expected](std::string_view current) { return current == expected; });
}

inline bool first_character_is(const char* name, char expected) noexcept {
    return inspect(name, [expected](std::string_view current) { return !current.empty() && current.front() == expected; });
}
}
