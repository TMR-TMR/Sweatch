#include "sweatch/loader/key_file.hpp"
#include <algorithm>
#include <limits>
#include <utility>

namespace sweatch::loader {
namespace {
constexpr std::size_t kMaxFileBytes = 1024U * 1024U;
constexpr std::size_t kMaxLineBytes = 4096U;
constexpr std::size_t kMaxEntries = 4096U;
int hex_value(char c) noexcept {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}
bool name_char(char c) noexcept {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c == '_' || c == '-';
}
std::string_view trim(std::string_view s) noexcept {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r')) s.remove_prefix(1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r')) s.remove_suffix(1);
    return s;
}
}
void clear_key_file(KeyFileView& keys) noexcept {
    for (auto& entry : keys.entries) {
        std::fill(entry.value.begin(), entry.value.end(), std::byte{0});
        std::fill(entry.name.begin(), entry.name.end(), '\0');
        entry.value_size = 0;
    }
    keys.entries.clear();
}
KeyFileParseResult parse_key_file(std::string_view input, KeyFileKind kind,
                                  KeyFileView& output) noexcept {
    clear_key_file(output);
    output.kind = kind;
    if (input.empty()) return {KeyFileError::EmptyInput, 0};
    if (input.size() > kMaxFileBytes) return {KeyFileError::FileTooLarge, 0};
    // Android file providers often expose UTF-8 text files saved with a BOM.
    if (input.size() >= 3U &&
        static_cast<unsigned char>(input[0]) == 0xEFU &&
        static_cast<unsigned char>(input[1]) == 0xBBU &&
        static_cast<unsigned char>(input[2]) == 0xBFU) input.remove_prefix(3U);
    // UTF-16 exports are not valid keys text for this parser.
    if (input.size() >= 2U &&
        ((static_cast<unsigned char>(input[0]) == 0xFFU && static_cast<unsigned char>(input[1]) == 0xFEU) ||
         (static_cast<unsigned char>(input[0]) == 0xFEU && static_cast<unsigned char>(input[1]) == 0xFFU)))
        return {KeyFileError::UnsupportedEncoding, 0};
    try {
        std::size_t cursor = 0;
        std::size_t line_number = 0;
        while (cursor < input.size()) {
            const auto newline = input.find('\n', cursor);
            const auto end = newline == std::string_view::npos ? input.size() : newline;
            auto line = trim(input.substr(cursor, end - cursor));
            ++line_number;
            if (line.find('\0') != std::string_view::npos) {
                clear_key_file(output);
                return {KeyFileError::UnsupportedEncoding, line_number};
            }
            cursor = newline == std::string_view::npos ? input.size() : newline + 1U;
            if (line.size() > kMaxLineBytes) { clear_key_file(output); return {KeyFileError::LineTooLong, line_number}; }
            if (line.empty() || line.front() == '#' || line.front() == ';') continue;
            const auto separator = line.find('=');
            if (separator == std::string_view::npos) { clear_key_file(output); return {KeyFileError::MissingSeparator, line_number}; }
            const auto name = trim(line.substr(0, separator));
            auto hex = trim(line.substr(separator + 1U));
            // Accept the common 0x-prefixed export form as well as plain hex.
            if (hex.size() >= 2U && hex[0] == '0' && (hex[1] == 'x' || hex[1] == 'X')) {
                hex.remove_prefix(2U);
            }
            if (name.empty() || !std::all_of(name.begin(), name.end(), name_char)) {
                clear_key_file(output); return {KeyFileError::InvalidName, line_number};
            }
            if (hex.size() != 32U && hex.size() != 64U) {
                clear_key_file(output); return {KeyFileError::InvalidKeyLength, line_number};
            }
            if (std::any_of(hex.begin(), hex.end(), [](char c) { return hex_value(c) < 0; })) {
                clear_key_file(output); return {KeyFileError::InvalidHex, line_number};
            }
            if (output.entries.size() >= kMaxEntries) {
                clear_key_file(output); return {KeyFileError::TooManyEntries, line_number};
            }
            if (find_key(output, name) != nullptr) {
                clear_key_file(output); return {KeyFileError::DuplicateName, line_number};
            }
            KeyEntry entry{};
            entry.name.assign(name);
            entry.value_size = static_cast<std::uint8_t>(hex.size() / 2U);
            for (std::size_t i = 0; i < entry.value_size; ++i) {
                const auto high = static_cast<unsigned>(hex_value(hex[i * 2U]));
                const auto low = static_cast<unsigned>(hex_value(hex[i * 2U + 1U]));
                entry.value[i] = std::byte((high << 4U) | low);
            }
            output.entries.push_back(std::move(entry));
        }
        if (output.entries.empty()) return {KeyFileError::EmptyInput, 0};
        return {};
    } catch (...) {
        clear_key_file(output);
        return {KeyFileError::AllocationFailure, 0};
    }
}
const KeyEntry* find_key(const KeyFileView& keys, std::string_view name) noexcept {
    for (const auto& entry : keys.entries) if (entry.name == name) return &entry;
    return nullptr;
}
const char* to_string(KeyFileError error) noexcept {
    switch (error) {
    case KeyFileError::None: return "none";
    case KeyFileError::EmptyInput: return "key file contains no entries";
    case KeyFileError::FileTooLarge: return "key file exceeds 1 MiB";
    case KeyFileError::LineTooLong: return "key file line exceeds 4096 bytes";
    case KeyFileError::MissingSeparator: return "key entry is missing '='";
    case KeyFileError::InvalidName: return "key name contains invalid characters";
    case KeyFileError::InvalidHex: return "key value contains non-hexadecimal characters";
    case KeyFileError::InvalidKeyLength: return "key value must contain 32 or 64 hexadecimal digits (16 or 32 bytes; optional 0x prefix)";
    case KeyFileError::DuplicateName: return "duplicate key name";
    case KeyFileError::TooManyEntries: return "key file contains too many entries";
    case KeyFileError::AllocationFailure: return "not enough memory to parse key file";
    case KeyFileError::UnsupportedEncoding: return "unsupported text encoding; save the key file as UTF-8";
    }
    return "unknown key file error";
}
}
