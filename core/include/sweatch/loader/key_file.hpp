#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace sweatch::loader {
enum class KeyFileKind : std::uint8_t { Production, Title };
enum class KeyFileError : std::uint8_t {
    None, EmptyInput, FileTooLarge, LineTooLong, MissingSeparator,
    InvalidName, InvalidHex, InvalidKeyLength, DuplicateName,
    TooManyEntries, AllocationFailure, UnsupportedEncoding
};
struct KeyEntry {
    std::string name;
    std::array<std::byte, 32> value{};
    std::uint8_t value_size{};
};
struct KeyFileView {
    KeyFileKind kind{KeyFileKind::Production};
    std::vector<KeyEntry> entries;
};
// Parses user-supplied prod.keys/title.keys text. Values are retained in memory;
// callers must never include them in logs, UI diagnostics or crash reports.
struct KeyFileParseResult {
    KeyFileError error{KeyFileError::None};
    std::size_t line{};
    explicit operator bool() const noexcept { return error == KeyFileError::None; }
};
KeyFileParseResult parse_key_file(std::string_view text, KeyFileKind kind,
                                  KeyFileView& output) noexcept;
const KeyEntry* find_key(const KeyFileView& keys, std::string_view name) noexcept;
void clear_key_file(KeyFileView& keys) noexcept;
const char* to_string(KeyFileError error) noexcept;
}
