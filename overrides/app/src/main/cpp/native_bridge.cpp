#include <jni.h>
#include <cstddef>
#include <span>
#include <string>
#include "sweatch/loader/nro_image.hpp"
#include "sweatch/loader/pfs0_archive.hpp"
#include "sweatch/loader/nso_image.hpp"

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
