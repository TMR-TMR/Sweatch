#include <jni.h>
#include <cstddef>
#include <span>
#include <string>
#include "sweatch/loader/nro_image.hpp"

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
