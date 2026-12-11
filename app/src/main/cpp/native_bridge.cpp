#include <jni.h>
#include <cstddef>
#include <span>
#include <string>
#include "sweatch/loader/nro_image.hpp"
#include "sweatch/loader/pfs0_archive.hpp"
#include "sweatch/loader/nso_image.hpp"
#include "sweatch/loader/key_file.hpp"
#include "sweatch/loader/key_store.hpp"
#include "sweatch/loader/nca_header_crypto.hpp"
#include "sweatch/loader/nca_header.hpp"
#include "sweatch/loader/nca_key_area.hpp"
#include <string_view>
#include "vulkan_probe.hpp"
#include "vulkan_diagnostics.hpp"

extern "C" JNIEXPORT jstring JNICALL
Java_app_sweatch_android_MainActivity_nativeInspectNro(JNIEnv* env, jobject, jbyteArray input) {
    if (input == nullptr) return env->NewStringUTF("Файл не выбран");
    const jsize length = env->GetArrayLength(input);
    if (length <= 0) return env->NewStringUTF("Пустой файл");
    jbyte* bytes = env->GetByteArrayElements(input, nullptr);
    if (bytes == nullptr) return env->NewStringUTF("Недостаточно памяти для чтения файла");
    sweatch::loader::NroImageView image{};
    const auto* data = reinterpret_cast<const std::byte*>(bytes);
    const auto result = sweatch::loader::parse_nro(
        std::span<const std::byte>(data, static_cast<std::size_t>(length)), image);
    std::string message;
    if (!result) {
        message = std::string("NRO0 не прошёл проверку: ") + sweatch::loader::to_string(result.error);
    } else {
        message = "NRO0: структура корректна\n";
        message += "Размер файла: " + std::to_string(image.file_size) + " байт\n";
        message += "Text: " + std::to_string(image.text.size) + " байт\n";
        message += "RO: " + std::to_string(image.ro.size) + " байт\n";
        message += "Data: " + std::to_string(image.data.size) + " байт\n";
        message += "BSS: " + std::to_string(image.bss_size) + " байт\n";
        message += "Загрузка и исполнение пока не реализованы.";
    }
    env->ReleaseByteArrayElements(input, bytes, JNI_ABORT);
    return env->NewStringUTF(message.c_str());
}

extern "C" JNIEXPORT jstring JNICALL
Java_app_sweatch_android_MainActivity_nativeInspectNsp(JNIEnv* env, jobject, jbyteArray input) {
    if (input == nullptr) return env->NewStringUTF("Файл не выбран");
    const jsize length = env->GetArrayLength(input);
    if (length <= 0) return env->NewStringUTF("Пустой файл");
    jbyte* bytes = env->GetByteArrayElements(input, nullptr);
    if (bytes == nullptr) return env->NewStringUTF("Недостаточно памяти для чтения файла");
    sweatch::loader::Pfs0ArchiveView archive{};
    const auto* data = reinterpret_cast<const std::byte*>(bytes);
    const auto result = sweatch::loader::parse_pfs0(
        std::span<const std::byte>(data, static_cast<std::size_t>(length)), archive);
    std::string message;
    if (!result) {
        message = std::string("NSP/PFS0 не прошёл проверку: ") + sweatch::loader::to_string(result.error);
    } else {
        message = "NSP: PFS0-контейнер корректен\\n";
        message += "Файлов внутри: " + std::to_string(archive.entries.size()) + "\\n";
        for (const auto& entry : archive.entries) {
            message += entry.name + " — " + std::to_string(entry.size) + " байт\\n";
        }
        message += "NCA-дешифрование и запуск игр пока не реализованы.";
    }
    env->ReleaseByteArrayElements(input, bytes, JNI_ABORT);
    return env->NewStringUTF(message.c_str());
}

extern "C" JNIEXPORT jstring JNICALL
Java_app_sweatch_android_MainActivity_nativeInspectNso(JNIEnv* env, jobject, jbyteArray input) {
    if (input == nullptr) return env->NewStringUTF("Файл не выбран");
    const jsize length = env->GetArrayLength(input);
    if (length <= 0) return env->NewStringUTF("Пустой файл");
    jbyte* bytes = env->GetByteArrayElements(input, nullptr);
    if (bytes == nullptr) return env->NewStringUTF("Недостаточно памяти для чтения файла");
    sweatch::loader::NsoImageView image{};
    const auto* data = reinterpret_cast<const std::byte*>(bytes);
    const auto result = sweatch::loader::parse_nso(
        std::span<const std::byte>(data, static_cast<std::size_t>(length)), image);
    std::string message;
    if (!result) {
        message = std::string("NSO0 не прошёл проверку: ") + sweatch::loader::to_string(result.error);
    } else {
        message = "NSO0: заголовок и сегменты корректны\\n";
        message += "Text: " + std::to_string(image.text.decompressed_size) + " байт";
        message += image.text.compressed ? " (сжат)\\n" : " (без сжатия)\\n";
        message += "RO: " + std::to_string(image.ro.decompressed_size) + " байт\\n";
        message += "Data: " + std::to_string(image.data.decompressed_size) + " байт\\n";
        message += "BSS: " + std::to_string(image.bss_size) + " байт\\n";
        message += "Декомпрессия, релокации и запуск ещё не реализованы.";
    }
    env->ReleaseByteArrayElements(input, bytes, JNI_ABORT);
    return env->NewStringUTF(message.c_str());
}


extern "C" JNIEXPORT jstring JNICALL
Java_app_sweatch_android_MainActivity_nativeValidateKeySet(
    JNIEnv* env, jobject, jbyteArray production_input, jbyteArray title_input) {
    if (production_input == nullptr || title_input == nullptr) {
        return env->NewStringUTF("Оба файла ключей должны быть выбраны");
    }
    const jsize production_length = env->GetArrayLength(production_input);
    const jsize title_length = env->GetArrayLength(title_input);
    if (production_length <= 0 || title_length <= 0 ||
        production_length > 1024 * 1024 || title_length > 1024 * 1024) {
        return env->NewStringUTF("Один из файлов пуст или превышает 1 MiB");
    }
    jbyte* production_bytes = env->GetByteArrayElements(production_input, nullptr);
    if (production_bytes == nullptr) return env->NewStringUTF("Недостаточно памяти для prod.keys");
    jbyte* title_bytes = env->GetByteArrayElements(title_input, nullptr);
    if (title_bytes == nullptr) {
        volatile jbyte* wipe = production_bytes;
        for (jsize i = 0; i < production_length; ++i) wipe[i] = 0;
        env->ReleaseByteArrayElements(production_input, production_bytes, JNI_ABORT);
        return env->NewStringUTF("Недостаточно памяти для title.keys");
    }
    sweatch::loader::KeyFileView production{};
    sweatch::loader::KeyFileView title{};
    sweatch::loader::KeyStore store{};
    const auto production_result = sweatch::loader::parse_key_file(
        std::string_view(reinterpret_cast<const char*>(production_bytes), static_cast<std::size_t>(production_length)),
        sweatch::loader::KeyFileKind::Production, production);
    const auto title_result = sweatch::loader::parse_key_file(
        std::string_view(reinterpret_cast<const char*>(title_bytes), static_cast<std::size_t>(title_length)),
        sweatch::loader::KeyFileKind::Title, title);
    std::string message;
    if (!production_result) {
        message = std::string("prod.keys: ") + sweatch::loader::to_string(production_result.error);
    } else if (!title_result) {
        message = std::string("title.keys: ") + sweatch::loader::to_string(title_result.error);
    } else {
        const auto merged = sweatch::loader::merge_key_files(production, title, store);
        if (!merged) {
            message = std::string("Наборы ключей не объединены: ") + sweatch::loader::to_string(merged.error);
        } else {
            message = "Наборы объединены в памяти. Уникальных записей: " +
                      std::to_string(merged.unique_entries) +
                      ". Проверка криптографической пригодности не выполнялась.";
        }
    }
    sweatch::loader::clear_key_store(store);
    sweatch::loader::clear_key_file(production);
    sweatch::loader::clear_key_file(title);
    volatile jbyte* wipe_production = production_bytes;
    volatile jbyte* wipe_title = title_bytes;
    for (jsize i = 0; i < production_length; ++i) wipe_production[i] = 0;
    for (jsize i = 0; i < title_length; ++i) wipe_title[i] = 0;
    env->ReleaseByteArrayElements(production_input, production_bytes, JNI_ABORT);
    env->ReleaseByteArrayElements(title_input, title_bytes, JNI_ABORT);
    return env->NewStringUTF(message.c_str());
}

extern "C" JNIEXPORT jstring JNICALL
Java_app_sweatch_android_MainActivity_nativeValidateKeyFile(
    JNIEnv* env, jobject, jbyteArray input, jboolean title_file) {
    if (input == nullptr) return env->NewStringUTF("Файл не выбран");
    const jsize length = env->GetArrayLength(input);
    if (length <= 0) return env->NewStringUTF("Файл пуст");
    if (length > 1024 * 1024) return env->NewStringUTF("Файл ключей превышает лимит 1 MiB");

    jbyte* bytes = env->GetByteArrayElements(input, nullptr);
    if (bytes == nullptr) return env->NewStringUTF("Недостаточно памяти для чтения файла");

    sweatch::loader::KeyFileView keys{};
    const auto kind = title_file == JNI_TRUE
        ? sweatch::loader::KeyFileKind::Title
        : sweatch::loader::KeyFileKind::Production;
    const auto parsed = sweatch::loader::parse_key_file(
        std::string_view(reinterpret_cast<const char*>(bytes), static_cast<std::size_t>(length)),
        kind, keys);

    std::string message;
    if (!parsed) {
        message = std::string("Формат файла не прошёл проверку: ") +
                  sweatch::loader::to_string(parsed.error);
        if (parsed.line != 0U) message += " (строка " + std::to_string(parsed.line) + ")";
    } else {
        message = "Формат файла корректен. Записей: " +
                  std::to_string(keys.entries.size()) +
                  ". Криптографическая проверка не выполнялась.";
    }

    sweatch::loader::clear_key_file(keys);
    volatile jbyte* wipe = bytes;
    for (jsize i = 0; i < length; ++i) wipe[i] = 0;
    env->ReleaseByteArrayElements(input, bytes, JNI_ABORT);
    return env->NewStringUTF(message.c_str());
}


namespace {
struct AndroidAesContext {
    JNIEnv* env;
    jobject activity;
    jmethodID method;
};

bool android_aes128_block(void* opaque,
                          std::span<const std::byte, 16> key,
                          std::span<const std::byte, 16> input,
                          std::span<std::byte, 16> output,
                          bool encrypt) noexcept {
    auto* context = static_cast<AndroidAesContext*>(opaque);
    JNIEnv* env = context->env;
    jbyteArray java_key = env->NewByteArray(16);
    jbyteArray java_input = env->NewByteArray(16);
    if (java_key == nullptr || java_input == nullptr) {
        if (java_key) env->DeleteLocalRef(java_key);
        if (java_input) env->DeleteLocalRef(java_input);
        return false;
    }
    env->SetByteArrayRegion(java_key, 0, 16, reinterpret_cast<const jbyte*>(key.data()));
    env->SetByteArrayRegion(java_input, 0, 16, reinterpret_cast<const jbyte*>(input.data()));
    auto result = static_cast<jbyteArray>(env->CallObjectMethod(
        context->activity, context->method, java_key, java_input,
        encrypt ? JNI_TRUE : JNI_FALSE));
    env->DeleteLocalRef(java_key);
    env->DeleteLocalRef(java_input);
    if (env->ExceptionCheck()) {
        env->ExceptionClear();
        if (result) env->DeleteLocalRef(result);
        return false;
    }
    if (result == nullptr || env->GetArrayLength(result) != 16) {
        if (result) env->DeleteLocalRef(result);
        return false;
    }
    env->GetByteArrayRegion(result, 0, 16, reinterpret_cast<jbyte*>(output.data()));
    env->DeleteLocalRef(result);
    const bool success = !env->ExceptionCheck();
    if (!success && env->ExceptionCheck()) env->ExceptionClear();
    return success;
}

bool android_aes_provider_self_test(AndroidAesContext& context) noexcept {
    constexpr std::array<std::byte,16> key{
        std::byte{0x00},std::byte{0x01},std::byte{0x02},std::byte{0x03},
        std::byte{0x04},std::byte{0x05},std::byte{0x06},std::byte{0x07},
        std::byte{0x08},std::byte{0x09},std::byte{0x0A},std::byte{0x0B},
        std::byte{0x0C},std::byte{0x0D},std::byte{0x0E},std::byte{0x0F}};
    constexpr std::array<std::byte,16> input{
        std::byte{0x00},std::byte{0x11},std::byte{0x22},std::byte{0x33},
        std::byte{0x44},std::byte{0x55},std::byte{0x66},std::byte{0x77},
        std::byte{0x88},std::byte{0x99},std::byte{0xAA},std::byte{0xBB},
        std::byte{0xCC},std::byte{0xDD},std::byte{0xEE},std::byte{0xFF}};
    constexpr std::array<std::byte,16> expected{
        std::byte{0x69},std::byte{0xC4},std::byte{0xE0},std::byte{0xD8},
        std::byte{0x6A},std::byte{0x7B},std::byte{0x04},std::byte{0x30},
        std::byte{0xD8},std::byte{0xCD},std::byte{0xB7},std::byte{0x80},
        std::byte{0x70},std::byte{0xB4},std::byte{0xC5},std::byte{0x5A}};
    std::array<std::byte,16> encrypted{}, recovered{};
    const bool encrypted_ok = android_aes128_block(&context,key,input,encrypted,true);
    const bool decrypted_ok = encrypted_ok &&
        android_aes128_block(&context,key,encrypted,recovered,false);
    return decrypted_ok && encrypted == expected && recovered == input;
}
}

extern "C" JNIEXPORT jstring JNICALL
Java_app_sweatch_android_MainActivity_nativeInspectNca(
    JNIEnv* env, jobject activity, jbyteArray nca_input, jlong nca_file_size,
    jbyteArray production_input, jbyteArray title_input) {
    if (nca_input == nullptr || production_input == nullptr || title_input == nullptr)
        return env->NewStringUTF("Для проверки NCA нужны файл и оба файла ключей");
    const jsize nca_length = env->GetArrayLength(nca_input);
    const jsize production_length = env->GetArrayLength(production_input);
    const jsize title_length = env->GetArrayLength(title_input);
    if (nca_length != 0xC00 || nca_file_size < 0xC00 || production_length <= 0 || title_length <= 0 ||
        production_length > 1024 * 1024 || title_length > 1024 * 1024)
        return env->NewStringUTF("Нужны первые 0xC00 байт NCA, корректный размер файла и файлы ключей до 1 MiB");

    jbyte* nca_bytes = env->GetByteArrayElements(nca_input, nullptr);
    jbyte* production_bytes = env->GetByteArrayElements(production_input, nullptr);
    jbyte* title_bytes = env->GetByteArrayElements(title_input, nullptr);
    if (!nca_bytes || !production_bytes || !title_bytes) {
        if (nca_bytes) env->ReleaseByteArrayElements(nca_input, nca_bytes, JNI_ABORT);
        if (production_bytes) env->ReleaseByteArrayElements(production_input, production_bytes, JNI_ABORT);
        if (title_bytes) env->ReleaseByteArrayElements(title_input, title_bytes, JNI_ABORT);
        return env->NewStringUTF("Недостаточно памяти для чтения NCA или ключей");
    }

    sweatch::loader::KeyFileView production{}, title{};
    sweatch::loader::KeyStore store{};
    sweatch::loader::NcaHeaderKey header_key{};
    std::array<std::byte, 0xC00> plaintext{};
    sweatch::loader::NcaContentKeyArea content_keys{};
    std::string message;
    const auto parsed_prod = sweatch::loader::parse_key_file(
        std::string_view(reinterpret_cast<const char*>(production_bytes), static_cast<std::size_t>(production_length)),
        sweatch::loader::KeyFileKind::Production, production);
    const auto parsed_title = sweatch::loader::parse_key_file(
        std::string_view(reinterpret_cast<const char*>(title_bytes), static_cast<std::size_t>(title_length)),
        sweatch::loader::KeyFileKind::Title, title);

    if (!parsed_prod) {
        message = std::string("prod.keys: ") + sweatch::loader::to_string(parsed_prod.error);
    } else if (!parsed_title) {
        message = std::string("title.keys: ") + sweatch::loader::to_string(parsed_title.error);
    } else {
        const auto merged = sweatch::loader::merge_key_files(production, title, store);
        if (!merged) {
            message = std::string("Не удалось объединить ключи: ") + sweatch::loader::to_string(merged.error);
        } else {
            const auto key_result = sweatch::loader::load_nca_header_key(store, header_key);
            if (key_result != sweatch::loader::NcaCryptoError::None) {
                message = std::string("Ключ заголовка: ") + sweatch::loader::to_string(key_result);
            } else {
                jclass activity_class = env->GetObjectClass(activity);
                const auto method = activity_class == nullptr ? nullptr :
                    env->GetMethodID(activity_class, "aes128EcbBlock", "([B[BZ)[B");
                if (activity_class != nullptr) env->DeleteLocalRef(activity_class);
                if (method == nullptr || env->ExceptionCheck()) {
                    if (env->ExceptionCheck()) env->ExceptionClear();
                    message = "Android AES provider недоступен";
                } else {
                    AndroidAesContext context{env, activity, method};
                    if (!android_aes_provider_self_test(context)) {
                        message = "Android AES provider не прошёл контрольный тест AES-128";
                    } else {
                    const auto decrypted = sweatch::loader::decrypt_nca_header(
                        std::span<const std::byte>(reinterpret_cast<const std::byte*>(nca_bytes),
                                                   static_cast<std::size_t>(nca_length)),
                        header_key, android_aes128_block, &context, plaintext);
                    if (!decrypted) {
                        message = std::string("NCA header: ") + sweatch::loader::to_string(decrypted.error);
                    } else {
                        sweatch::loader::NcaHeaderView header{};
                        const auto parsed = sweatch::loader::parse_nca_header(
                            plaintext, static_cast<std::uint64_t>(nca_file_size), header);
                        if (!parsed) {
                            message = std::string("Заголовок расшифрован, но не прошёл проверку: ") +
                                      sweatch::loader::to_string(parsed.error);
                        } else {
                            message = "NCA: заголовок успешно расшифрован и разобран\\n";
                            message += "Версия: " + std::string(header.magic.data(), 4) + "\\n";
                            message += "Program ID: " + std::to_string(header.program_id) + "\\n";
                            message += "Размер: " + std::to_string(header.content_size) + " байт\\n";
                            std::size_t section_count = 0;
                            for (std::size_t i=0;i<header.sections.size();++i) {
                                const auto& section=header.sections[i];
                                if (!section.present) continue;
                                ++section_count;
                                const char* fs_type=section.fs_type==0U ? "RomFS" : "PartitionFS";
                                const char* encryption="unknown";
                                switch(section.encryption_type) {
                                case 0: encryption="Auto"; break;
                                case 1: encryption="None"; break;
                                case 2: encryption="AES-XTS"; break;
                                case 3: encryption="AES-CTR"; break;
                                case 4: encryption="AES-CTR-Ex"; break;
                                case 5: encryption="AES-CTR-SkipLayerHash"; break;
                                case 6: encryption="AES-CTR-Ex-SkipLayerHash"; break;
                                default: break;
                                }
                                message += "Секция " + std::to_string(i) + ": " + fs_type +
                                    ", hash=" + std::to_string(section.hash_type) +
                                    ", crypto=" + encryption + "\\n";
                            }
                            message += "Секций: " + std::to_string(section_count) + "\\n";
                            bool has_rights_id=false;
                            for (const auto value : header.rights_id)
                                if (value != std::byte{0}) has_rights_id=true;
                            if (has_rights_id) {
                                message += "Rights ID: требуется внешний title key.\\n";
                            } else {
                                const auto encrypted_area=std::span<const std::byte,0x40>(
                                    plaintext.data()+0x300U,0x40U);
                                const auto area_result=sweatch::loader::decrypt_nca_key_area(
                                    store,header,encrypted_area,android_aes128_block,&context,content_keys);
                                if (area_result==sweatch::loader::NcaKeyAreaError::None)
                                    message += "Key area: расшифрована (4 ключа).\\n";
                                else
                                    message += std::string("Key area: ") +
                                        sweatch::loader::to_string(area_result) + "\\n";
                            }
                            message += "Расшифровка содержимого секций и запуск игры ещё не реализованы.";
                        }
                    }
                    }
                }
            }
        }
    }

    sweatch::loader::clear_key_store(store);
    sweatch::loader::clear_key_file(production);
    sweatch::loader::clear_key_file(title);
    header_key.clear();
    volatile std::byte* wipe_plain = plaintext.data();
    for (std::size_t i = 0; i < plaintext.size(); ++i) wipe_plain[i] = std::byte{0};
    volatile jbyte* wipe_prod = production_bytes;
    volatile jbyte* wipe_title = title_bytes;
    for (jsize i = 0; i < production_length; ++i) wipe_prod[i] = 0;
    for (jsize i = 0; i < title_length; ++i) wipe_title[i] = 0;
    env->ReleaseByteArrayElements(nca_input, nca_bytes, JNI_ABORT);
    env->ReleaseByteArrayElements(production_input, production_bytes, JNI_ABORT);
    env->ReleaseByteArrayElements(title_input, title_bytes, JNI_ABORT);
    return env->NewStringUTF(message.c_str());
}


extern "C" JNIEXPORT jstring JNICALL
Java_app_sweatch_android_MainActivity_nativeProbeVulkan(JNIEnv* env, jobject) {
    const std::string report = sweatch::platform::probe_vulkan();
    return env->NewStringUTF(report.c_str());
}


extern "C" JNIEXPORT jstring JNICALL
Java_app_sweatch_android_MainActivity_nativeRunVulkanDiagnostics(JNIEnv* env, jobject) {
    const std::string report = sweatch::platform::run_vulkan_diagnostics();
    return env->NewStringUTF(report.c_str());
}
