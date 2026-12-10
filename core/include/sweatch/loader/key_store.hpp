#pragma once
#include "sweatch/loader/key_file.hpp"

namespace sweatch::loader {

enum class KeyStoreError : std::uint8_t {
    None,
    ConflictingDuplicate,
    TooManyEntries,
    AllocationFailure,
    InvalidInput
};

struct KeyStore {
    std::vector<KeyEntry> entries;
};

struct KeyStoreMergeResult {
    KeyStoreError error{KeyStoreError::None};
    std::size_t production_entries{};
    std::size_t title_entries{};
    std::size_t unique_entries{};
    explicit operator bool() const noexcept { return error == KeyStoreError::None; }
};

// Merges already parsed user key files. Identical duplicate names are deduplicated;
// a duplicate name with different bytes rejects the complete merge.
KeyStoreMergeResult merge_key_files(const KeyFileView& production,
                                    const KeyFileView& title,
                                    KeyStore& output) noexcept;
const KeyEntry* find_key(const KeyStore& store, std::string_view name) noexcept;
void clear_key_store(KeyStore& store) noexcept;
const char* to_string(KeyStoreError error) noexcept;

}
