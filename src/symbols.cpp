#include "symbols.hpp"

#include <algorithm>
#include <cstring>
#include <format>
#include <fstream>
#include <vector>

#include <elf.h>

namespace ac {
namespace {

template <class T>
std::vector<T> read_table(std::ifstream& file, std::uint64_t offset, std::uint64_t count) {
    constexpr std::uint64_t limit = 256 * 1024 * 1024 / sizeof(T);  // a damaged header must not eat all memory
    if (count > limit) return {};
    std::vector<T> table(count);
    file.seekg(static_cast<std::streamoff>(offset));
    if (!file.read(reinterpret_cast<char*>(table.data()), static_cast<std::streamsize>(count * sizeof(T)))) return {};
    return table;
}

}  // namespace

std::expected<Symbols, std::string> load_symbols(const std::filesystem::path& elf,
                                                 std::span<const std::string_view> names) {
    std::ifstream file(elf, std::ios::binary);
    Elf64_Ehdr header{};
    if (!file.read(reinterpret_cast<char*>(&header), sizeof header) ||
        std::memcmp(header.e_ident, ELFMAG, SELFMAG) != 0 || header.e_ident[EI_CLASS] != ELFCLASS64 ||
        header.e_machine != EM_X86_64)
        return std::unexpected("The game is not a 64-bit x86 Linux program.");

    Symbols result;
    const auto sections = read_table<Elf64_Shdr>(file, header.e_shoff, header.e_shnum);
    for (const auto& section : sections) {
        if (section.sh_type != SHT_SYMTAB || section.sh_link >= sections.size()) continue;
        const auto& strings = sections[section.sh_link];
        auto text = read_table<char>(file, strings.sh_offset, strings.sh_size);
        text.push_back('\0');
        for (const auto& symbol : read_table<Elf64_Sym>(file, section.sh_offset, section.sh_size / sizeof(Elf64_Sym))) {
            const auto type = ELF64_ST_TYPE(symbol.st_info);
            if ((type != STT_OBJECT && type != STT_FUNC) || symbol.st_name >= text.size()) continue;
            const std::string_view name = &text[symbol.st_name];
            if (std::ranges::find(names, name) != names.end()) result.emplace(name, symbol.st_value);
        }
    }

    for (const auto name : names)
        if (!result.contains(name))
            return std::unexpected(std::format(
                "This build of the game has no symbol \"{}\". Use the official Linux download, not a repackaged one.",
                name));
    return result;
}

}  // namespace ac
