#include "sweatch/loader/key_store.hpp"
#include <algorithm>
#include <utility>

namespace sweatch::loader {
namespace {
constexpr std::size_t kMaxStoreEntries = 8192;

bool same_value(const KeyEntry& a, const KeyEntry& b) noexcept {
    if (a.value_size != b.value_size) return false;
    for (std::size_t i = 0; i < a.value_size; ++i) {
        if (a.value[i] != b.value[i]) return false;
    }
    return true;
}

void wipe_entry(KeyEntry& entry) noexcept {
    std::fill(entry.value.begin(), entry.value.end(), std::byte{0});
    std::fill(entry.name.begin(), entry.name.end(), '\0');
    entry.value_size = 0;
}
}

void clear_key_store(KeyStore& store) noexcept {
    for (auto& entry : store.entries) wipe_entry(entry);
    store.entries.clear();
}

const KeyEntry* find_key(const KeyStore& store, std::string_view name) noexcept {
    for (const auto& entry : store.entries) {
        if (entry.name == name) return &entry;
    }
    return nullptr;
}

KeyStoreMergeResult merge_key_files(const KeyFileView& production,
                                    const KeyFileView& title,
                                    KeyStore& output) noexcept {
    clear_key_store(output);
    if (production.kind != KeyFileKind::Production ||
        title.kind != KeyFileKind::Title) {
        return {KeyStoreError::InvalidInput, production.entries.size(),
                title.entries.size(), 0};
    }

    try {
        const auto append = [&output](const KeyFileView& input) -> KeyStoreError {
            for (const auto& entry : input.entries) {
                if ((entry.value_size != 16U && entry.value_size != 32U) || entry.name.empty()) {
                    return KeyStoreError::InvalidInput;
                }
                const auto* existing = find_key(output, entry.name);
                if (existing != nullptr) {
                    if (!same_value(*existing, entry)) {
                        return KeyStoreError::ConflictingDuplicate;
                    }
                    continue;
                }
                if (output.entries.size() >= kMaxStoreEntries) {
                    return KeyStoreError::TooManyEntries;
                }
                output.entries.push_back(entry);
            }
            return KeyStoreError::None;
        };

        auto error = append(production);
        if (error == KeyStoreError::None) error = append(title);
        if (error != KeyStoreError::None) {
            clear_key_store(output);
            return {error, production.entries.size(), title.entries.size(), 0};
        }
        return {KeyStoreError::None, production.entries.size(),
                title.entries.size(), output.entries.size()};
    } catch (...) {
        clear_key_store(output);
        return {KeyStoreError::AllocationFailure, production.entries.size(),
                title.entries.size(), 0};
    }
}

const char* to_string(KeyStoreError error) noexcept {
    switch (error) {
    case KeyStoreError::None: return "none";
    case KeyStoreError::ConflictingDuplicate: return "conflicting duplicate key name";
    case KeyStoreError::TooManyEntries: return "key store contains too many entries";
    case KeyStoreError::AllocationFailure: return "not enough memory to merge key files";
    case KeyStoreError::InvalidInput: return "invalid key-file view";
    }
    return "unknown key store error";
}
}
