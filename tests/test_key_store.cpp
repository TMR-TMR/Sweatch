#include "sweatch/loader/key_store.hpp"
#include <cassert>
#include <string>

using namespace sweatch::loader;

int main() {
    KeyFileView production{};
    KeyFileView title{};
    KeyStore store{};

    const auto p = parse_key_file(
        "header_key=00112233445566778899aabbccddeeff\n"
        "shared_key=ffeeddccbbaa99887766554433221100\n",
        KeyFileKind::Production, production);
    const auto t = parse_key_file(
        "titlekek_00=0123456789abcdeffedcba9876543210\n"
        "shared_key=ffeeddccbbaa99887766554433221100\n",
        KeyFileKind::Title, title);
    assert(p && t);

    auto merged = merge_key_files(production, title, store);
    assert(merged);
    assert(merged.production_entries == 2);
    assert(merged.title_entries == 2);
    assert(merged.unique_entries == 3);
    assert(find_key(store, "header_key") != nullptr);
    assert(find_key(store, "titlekek_00") != nullptr);
    assert(find_key(store, "missing") == nullptr);

    clear_key_store(store);
    assert(store.entries.empty());

    clear_key_file(title);
    assert(parse_key_file(
        "shared_key=00000000000000000000000000000000\n",
        KeyFileKind::Title, title));
    merged = merge_key_files(production, title, store);
    assert(merged.error == KeyStoreError::ConflictingDuplicate);
    assert(store.entries.empty());

    clear_key_file(production);
    clear_key_file(title);

    KeyFileView wrong_kind{};
    assert(parse_key_file("key=00112233445566778899aabbccddeeff\\n", KeyFileKind::Title, wrong_kind));
    merged = merge_key_files(wrong_kind, title, store);
    assert(merged.error == KeyStoreError::InvalidInput);
    clear_key_file(wrong_kind);
}
