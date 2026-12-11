package app.sweatch.android

import android.content.Context
import java.io.File
import java.util.concurrent.TimeUnit

/**
 * Android-side owner of the app-private Linux runtime.
 * The supervisor accepts argv and never constructs a shell command.
 */
internal class LinuxRuntimeManager(context: Context) {
    private val appContext = context.applicationContext
    private val rootfs = File(appContext.filesDir, "runtime/arch-arm64")
    // Native payloads are extracted by PackageManager into nativeLibraryDir.
    // The executable will be shipped here under this name in a later build step.
    private val proot = File(appContext.applicationInfo.nativeLibraryDir, "libproot.so")

    data class Status(
        val rootfsReady: Boolean,
        val prootReady: Boolean,
        val architecture: String,
        val details: String
    ) {
        val canLaunch: Boolean get() = rootfsReady && prootReady
    }

    data class CommandResult(val exitCode: Int, val stdout: String, val stderr: String)

    fun inspect(): Status {
        val rootfsShell = File(rootfs, "usr/bin/env")
        val loader = File(rootfs, "lib/ld-linux-aarch64.so.1")
        val mergedUsrLoader = File(rootfs, "usr/lib/ld-linux-aarch64.so.1")
        val rootfsReady = rootfs.isDirectory && rootfsShell.isFile && (loader.exists() || mergedUsrLoader.isFile)
        val talloc = File(appContext.applicationInfo.nativeLibraryDir, "libtalloc.so")
        val prootReady = isArm64Elf(proot) && proot.canExecute() && talloc.isFile
        val details = buildString {
            append("Rootfs: ")
            append(if (rootfsReady) "похоже на AArch64 Linux" else "не установлен или неполный")
            append("\nPRoot: ")
            append(if (prootReady) "найден вместе с libtalloc" else "не включён в APK или отсутствует libtalloc.so")
            append("\nПуть PRoot: ")
            append(proot.absolutePath)
            if (rootfs.isDirectory && !rootfsReady) {
                append("\nНе найдены обязательные файлы /usr/bin/env и /lib/ld-linux-aarch64.so.1")
            }
        }
        return Status(rootfsReady, prootReady, "arm64-v8a", details)
    }

    private fun isArm64Elf(file: File): Boolean {
        if (!file.isFile || file.length() < 20) return false
        return try {
            file.inputStream().use { input ->
                val header = ByteArray(20)
                var offset = 0
                while (offset < header.size) {
                    val count = input.read(header, offset, header.size - offset)
                    if (count < 0) return false
                    offset += count
                }
                header[0] == 0x7f.toByte() &&
                    header[1] == 'E'.code.toByte() &&
                    header[2] == 'L'.code.toByte() &&
                    header[3] == 'F'.code.toByte() &&
                    header[4] == 2.toByte() && // ELFCLASS64
                    header[5] == 1.toByte() && // little endian
                    (header[18].toInt() and 0xff) == 183 && // EM_AARCH64
                    header[19] == 0.toByte()
            }
        } catch (_: Exception) {
            false
        }
    }

    /**
     * Run a two-stage diagnostic: first verify that the Android linker can start
     * the PRoot executable, then run the guest command with verbose PRoot tracing.
     * This distinguishes a native PRoot crash from a crash in the guest rootfs.
     */
    fun runSmokeTest(timeoutSeconds: Long = 8): CommandResult {
        val status = inspect()
        check(status.canLaunch) { "Linux Runtime не готов: ${status.details}" }

        fun execute(args: List<String>, timeout: Long): CommandResult {
            val process = ProcessBuilder(listOf(proot.absolutePath) + args)
                .directory(appContext.filesDir)
                .redirectErrorStream(false)
                .apply {
                    environment().clear()
                    environment()["HOME"] = "/root"
                    environment()["PATH"] = "/usr/bin:/bin"
                    environment()["LANG"] = "C"
                    environment()["LD_LIBRARY_PATH"] = appContext.applicationInfo.nativeLibraryDir
                }
                .start()

            val stdout = StringBuilder()
            val stderr = StringBuilder()
            fun drain(stream: java.io.InputStream, target: StringBuilder) {
                stream.bufferedReader().useLines { lines ->
                    lines.forEach { line ->
                        synchronized(target) {
                            if (target.length < 16 * 1024) target.append(line).append('\\n')
                        }
                    }
                }
            }
            val outReader = Thread { drain(process.inputStream, stdout) }.apply { start() }
            val errReader = Thread { drain(process.errorStream, stderr) }.apply { start() }

            if (!process.waitFor(timeout, TimeUnit.SECONDS)) {
                process.destroy()
                if (!process.waitFor(500, TimeUnit.MILLISECONDS)) process.destroyForcibly()
                outReader.join(500)
                errReader.join(500)
                throw IllegalStateException("Команда PRoot превысила лимит ${timeout}s")
            }
            outReader.join(1000)
            errReader.join(1000)
            return CommandResult(process.exitValue(), stdout.toString(), stderr.toString())
        }

        val preflight = execute(listOf("--version"), minOf(timeoutSeconds, 4))
        if (preflight.exitCode != 0) {
            return CommandResult(
                preflight.exitCode,
                preflight.stdout,
                "PRoot не прошёл предварительный запуск (--version). Это сбой самого native PRoot, до запуска rootfs.\\n" +
                    preflight.stderr
            )
        }

        val guest = execute(
            listOf(
                "--verbose=9", "--kill-on-exit", "-0",
                "-r", rootfs.absolutePath, "-w", "/", "/usr/bin/uname", "-m"
            ),
            timeoutSeconds
        )
        return CommandResult(
            guest.exitCode,
            guest.stdout,
            "PRoot preflight: OK (${preflight.stdout.trim()})\\n" + guest.stderr
        )
    }
}
