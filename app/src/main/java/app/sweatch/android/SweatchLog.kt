package app.sweatch.android

import android.content.Context
import java.io.File
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale

/** Persistent event journal. Keeps the most recent 2 MiB with line-safe rotation. */
internal object SweatchLog {
    private const val MAX_BYTES = 2 * 1024 * 1024L
    private const val KEEP_BYTES = 1536 * 1024L
    private val lock = Any()

    fun write(context: Context, event: String, error: Throwable? = null) {
        synchronized(lock) {
            runCatching {
                val file = File(context.applicationContext.filesDir, "logs/sweatch.log")
                file.parentFile?.mkdirs()
                val timestamp = SimpleDateFormat("yyyy-MM-dd HH:mm:ss.SSS", Locale.US).format(Date())
                val entry = buildString {
                    append(timestamp).append("  [").append(Thread.currentThread().name).append("]  ")
                        .append(event.replace('\n', ' ').replace('\r', ' ')).append('\n')
                    if (error != null) {
                        append(error.javaClass.name).append(": ").append(error.message ?: "").append('\n')
                        error.stackTrace.take(40).forEach { append("  at ").append(it).append('\n') }
                        error.cause?.let { append("Caused by: ").append(it.javaClass.name).append(": ").append(it.message ?: "").append('\n') }
                    }
                }
                val entryBytes = entry.toByteArray(Charsets.UTF_8)
                if (file.exists() && file.length() + entryBytes.size > MAX_BYTES) {
                    val old = file.readBytes()
                    var start = (old.size - KEEP_BYTES.toInt()).coerceAtLeast(0)
                    while (start < old.size && old[start] != '\n'.code.toByte()) start++
                    if (start < old.size) start++
                    val tail = old.copyOfRange(start, old.size)
                    file.writeBytes(tail)
                    file.appendText("\n--- журнал ротирован: сохранены последние записи ---\n", Charsets.UTF_8)
                }
                file.appendText(entry, Charsets.UTF_8)
            }
        }
    }

    fun read(context: Context): String {
        val file = File(context.applicationContext.filesDir, "logs/sweatch.log")
        return if (file.isFile) runCatching { file.readText(Charsets.UTF_8) }
            .getOrElse { "Не удалось прочитать журнал: ${it.message}" }
        else "Журнал пока пуст. Записи появятся после начала работы приложения."
    }

    fun clear(context: Context) {
        synchronized(lock) {
            val file = File(context.applicationContext.filesDir, "logs/sweatch.log")
            runCatching { file.delete() }
            write(context, "Журнал очищен пользователем")
        }
    }
}
