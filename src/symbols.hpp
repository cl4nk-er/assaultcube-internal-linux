// Looks up global variables and functions by name in an ELF file, so no addresses are hard-coded.
#pragma once

#include <cstdint>
#include <expected>
#include <filesystem>
#include <map>
#include <span>
#include <string>
#include <string_view>

namespace ac {

/// Names and the addresses they were linked for.
using Symbols = std::map<std::string, std::uint64_t, std::less<>>;

/// Fails if any of the names is missing.
std::expected<Symbols, std::string> load_symbols(const std::filesystem::path& elf,
                                                 std::span<const std::string_view> names);

}  // namespace ac
