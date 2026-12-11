package app.sweatch.android

import android.content.Context
import java.io.File
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale

/** Small persistent diagnostic journal. Keeps the most recent 512 KiB. */
internal object SweatchLog {
    private const val MAX_BYTES = 512 * 1024L
    private const val KEEP_BYTES = 384 * 1024L
    private val lock = Any()

    fun write(context: Context, event: String, error: Throwable? = null) {
        synchronized(lock) {
            runCatching {
                val file = File(context.applicationContext.filesDir, "logs/sweatch.log")
                file.parentFile?.mkdirs()
                val timestamp = SimpleDateFormat("yyyy-MM-dd HH:mm:ss.SSS", Locale.US).format(Date())
                val entry = buildString {
                    append(timestamp).append("  ").append(event.replace('\n', ' ')).append('\n')
                    if (error != null) {
                        append(error.javaClass.name).append(": ").append(error.message ?: "").append('\n')
                        error.stackTrace.take(40).forEach { append("  at ").append(it).append('\n') }
                        error.cause?.let { append("Caused by: ").append(it.javaClass.name).append(": ").append(it.message ?: "").append('\n') }
                    }
                }
                if (file.exists() && file.length() + entry.toByteArray(Charsets.UTF_8).size > MAX_BYTES) {
                    val old = file.readBytes()
                    val tail = old.takeLast(KEEP_BYTES.toInt()).toByteArray()
                    file.writeBytes(tail)
                    file.appendText("\n--- журнал сокращён: сохранены последние записи ---\n", Charsets.UTF_8)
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
