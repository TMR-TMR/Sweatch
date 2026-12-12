package app.sweatch.android

import android.content.Context
import android.net.Uri
import android.os.Build
import java.io.File
import java.io.FileOutputStream
import java.util.concurrent.ConcurrentHashMap

/** Android/ARM64-Linux command boundary. Commands cross as argv, not shell text. */
internal class HybridCommandBridge(context: Context) {
    enum class Domain { ANDROID, LINUX }

    data class Request(
        val command: String,
        val args: List<String> = emptyList(),
        val workingDirectory: String = "/",
        val environment: Map<String, String> = emptyMap(),
        val timeoutSeconds: Long = 60,
        val stdin: ByteArray? = null
    )

    data class Result(val domain: Domain, val exitCode: Int, val stdout: String, val stderr: String) {
        val succeeded: Boolean get() = exitCode == 0
    }

    private val app = context.applicationContext
    private val linux = LinuxRuntimeManager(app)
    private val bridgeRoot = File(app.filesDir, "bridge")
    private val inputDir = File(bridgeRoot, "input")
    private val outputDir = File(bridgeRoot, "output")
    private val androidHandlers = ConcurrentHashMap<String, (List<String>) -> Result>()

    init {
        check(inputDir.mkdirs() || inputDir.isDirectory)
        check(outputDir.mkdirs() || outputDir.isDirectory)
    }

    fun registerAndroidHandler(command: String, handler: (List<String>) -> Result) {
        require(command.startsWith("android.") && command != "android.device.info" &&
            command != "android.storage.info") { "Недопустимое имя Android handler" }
        androidHandlers[command] = handler
    }

    /** android.* routes to Android; linux.* routes to the ARM64 rootfs. Bare commands default to Linux. */
    fun execute(request: Request): Result {
        require(request.command.isNotBlank()) { "Пустая команда" }
        require(request.command.none { it == '\u0000' }) { "NUL в имени команды" }
        val domain = if (request.command.startsWith("android.")) Domain.ANDROID else Domain.LINUX
        val started = System.nanoTime()
        SweatchLog.write(app, "Bridge start: ${domain.name} ${request.command}; argc=${request.args.size}; timeout=${request.timeoutSeconds}s")
        return try {
            val result = if (domain == Domain.ANDROID) {
                executeAndroid(request)
            } else {
                val executable = request.command.removePrefix("linux.")
                require(executable.isNotBlank()) { "Не указана Linux-команда" }
                val command = linux.runCommand(
                    listOf(executable) + request.args,
                    request.workingDirectory,
                    request.environment,
                    request.timeoutSeconds,
                    request.stdin
                )
                Result(Domain.LINUX, command.exitCode, command.stdout, command.stderr)
            }
            val elapsedMs = (System.nanoTime() - started) / 1_000_000L
            SweatchLog.write(app, "Bridge finish: ${domain.name} ${request.command}; exit=${result.exitCode}; elapsed=${elapsedMs}ms")
            result
        } catch (error: Throwable) {
            SweatchLog.write(app, "Bridge failed: ${domain.name} ${request.command}", error)
            throw error
        }
    }

    private fun executeAndroid(request: Request): Result = when (request.command) {
        "android.device.info" -> Result(
            Domain.ANDROID, 0,
            "manufacturer=" + Build.MANUFACTURER + "\nmodel=" + Build.MODEL +
                "\ndevice=" + Build.DEVICE + "\nrelease=" + Build.VERSION.RELEASE +
                "\nsdk=" + Build.VERSION.SDK_INT + "\nabis=" + Build.SUPPORTED_ABIS.joinToString() + "\n",
            ""
        )
        "android.storage.info" -> {
            val stat = android.os.StatFs(app.filesDir.absolutePath)
            Result(
                Domain.ANDROID, 0,
                "files=" + app.filesDir.absolutePath + "\navailable=" + stat.availableBytes +
                    "\ntotal=" + stat.totalBytes + "\n",
                ""
            )
        }
        else -> androidHandlers[request.command]?.invoke(request.args)
            ?: Result(Domain.ANDROID, 127, "", "Неизвестная Android-команда: " + request.command)
    }

    /** Bounded SAF-to-Linux staging for helper inputs, never for multi-gigabyte game images. */
    fun stageDocument(uri: Uri, fileName: String, maxBytes: Long = 256L * 1024 * 1024): File {
        SweatchLog.write(app, "SAF staging started: $fileName; limit=$maxBytes bytes")
        require(fileName.matches(Regex("[A-Za-z0-9._-]{1,120}"))) { "Недопустимое имя файла" }
        require(maxBytes in 1..(1024L * 1024 * 1024)) { "Некорректный лимит копирования" }
        val target = File(inputDir, fileName)
        val temp = File(inputDir, fileName + ".part")
        val input = app.contentResolver.openInputStream(uri)
            ?: throw IllegalStateException("Android не смог открыть выбранный документ")
        try {
            input.use { source ->
                FileOutputStream(temp).use { sink ->
                    val buffer = ByteArray(128 * 1024)
                    var copied = 0L
                    while (true) {
                        val count = source.read(buffer)
                        if (count < 0) break
                        if (count == 0) continue
                        copied += count
                        require(copied <= maxBytes) { "Файл превысил лимит передачи " + maxBytes + " байт" }
                        sink.write(buffer, 0, count)
                    }
                    sink.fd.sync()
                }
            }
            if (target.exists()) check(target.delete()) { "Не удалось заменить staged-файл" }
            check(temp.renameTo(target)) { "Не удалось завершить передачу файла в Linux bridge" }
            SweatchLog.write(app, "SAF staging completed: $fileName; bytes=$copied; guest=/sweatch/input/$fileName")
            return target
        } catch (error: Throwable) {
            temp.delete()
            SweatchLog.write(app, "SAF staging failed: $fileName", error)
            throw error
        }
    }

    fun sharedPath(file: File): String {
        val canonicalRoot = bridgeRoot.canonicalFile
        val canonicalFile = file.canonicalFile
        require(canonicalFile.toPath().startsWith(canonicalRoot.toPath())) {
            "Файл находится вне каталога обмена Sweatch"
        }
        return "/sweatch/" + canonicalFile.relativeTo(canonicalRoot).invariantSeparatorsPath
    }

    fun outputFile(fileName: String): File {
        require(fileName.matches(Regex("[A-Za-z0-9._-]{1,120}"))) { "Недопустимое имя файла" }
        return File(outputDir, fileName)
    }

    /** Copies a Linux-produced artifact back to an Android SAF destination. */
    fun copyOutputTo(fileName: String, destination: Uri) {
        val source = outputFile(fileName)
        require(source.isFile) { "Linux bridge не создал файл: " + fileName }
        val output = app.contentResolver.openOutputStream(destination, "wt")
            ?: throw IllegalStateException("Android не смог открыть файл назначения")
        source.inputStream().use { input ->
            output.use { sink -> input.copyTo(sink, 128 * 1024) }
        }
        SweatchLog.write(app, "Linux output exported through SAF: $fileName; bytes=${source.length()}")
    }
}
