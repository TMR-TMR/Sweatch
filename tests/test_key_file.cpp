#include "sweatch/loader/key_file.hpp"
#include <cassert>
#include <string>
using namespace sweatch::loader;
int main() {
    KeyFileView keys{};
    const std::string valid =
        "# user-owned keys\r\n"
        "header_key = 00112233445566778899aabbccddeeff\n"
        "titlekek_00=ffeeddccbbaa99887766554433221100\n";
    auto result = parse_key_file(valid, KeyFileKind::Production, keys);
    assert(result && keys.kind == KeyFileKind::Production && keys.entries.size() == 2);
    const auto* header = find_key(keys, "header_key");
    assert(header && header->value_size == 16);
    assert(header->value[0] == std::byte{0x00} && header->value[15] == std::byte{0xFF});
    assert(find_key(keys, "missing") == nullptr);

    result = parse_key_file("rights_id=00112233445566778899aabbccddeeff\n",
                            KeyFileKind::Title, keys);
    assert(result && keys.kind == KeyFileKind::Title && keys.entries.size() == 1);

    result = parse_key_file("header_key = 0x00112233445566778899aabbccddeeff\\n",
                            KeyFileKind::Production, keys);
    assert(result && keys.entries.size() == 1);
    header = find_key(keys, "header_key");
    assert(header && header->value_size == 16 && header->value[15] == std::byte{0xFF});

    assert(parse_key_file("bad line\n", KeyFileKind::Production, keys).error == KeyFileError::MissingSeparator);
    assert(parse_key_file("key=xyz\n", KeyFileKind::Production, keys).error == KeyFileError::InvalidKeyLength);
    assert(parse_key_file("key=00112233445566778899aabbccddeefg\n", KeyFileKind::Production, keys).error == KeyFileError::InvalidHex);
    assert(parse_key_file("bad name=00112233445566778899aabbccddeeff\n", KeyFileKind::Production, keys).error == KeyFileError::InvalidName);
    assert(parse_key_file("key=00112233445566778899aabbccddeeff\nkey=00112233445566778899aabbccddeeff\n",
                          KeyFileKind::Production, keys).error == KeyFileError::DuplicateName);
    assert(keys.entries.empty());
    const std::string bom = "\xEF\xBB\xBF" "header_key=00112233445566778899aabbccddeeff\n";
    result = parse_key_file(bom, KeyFileKind::Production, keys);
    assert(result && find_key(keys, "header_key") != nullptr);
    const std::string utf16_bom = "\xFF\xFE" "k";
    assert(parse_key_file(utf16_bom, KeyFileKind::Production, keys).error == KeyFileError::UnsupportedEncoding);
    assert(parse_key_file("", KeyFileKind::Title, keys).error == KeyFileError::EmptyInput);
    clear_key_file(keys);
    assert(keys.entries.empty());
}
