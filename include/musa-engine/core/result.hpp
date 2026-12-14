#pragma once

#include <expected>
#include <string>

namespace musa {

template <class T>
using Result = std::expected<T, std::string>;

inline std::unexpected<std::string> failure(std::string message) { return std::unexpected{std::move(message)}; }

}
