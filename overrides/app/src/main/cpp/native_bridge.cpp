#include <jni.h>
#include <cstddef>
#include <span>
#include <string>
#include "sweatch/loader/nro_image.hpp"
#include "sweatch/loader/pfs0_archive.hpp"
#include "sweatch/loader/nso_image.hpp"
#include "sweatch/loader/key_file.hpp"
#include <string_view>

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
