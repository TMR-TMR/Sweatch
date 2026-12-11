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
    private val rootfs = File(appContext.filesDir, "linux/rootfs")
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
        val rootfsReady = rootfs.isDirectory && rootfsShell.isFile && loader.isFile
        val prootReady = proot.isFile && proot.canExecute()
        val details = buildString {
            append("Rootfs: ")
            append(if (rootfsReady) "похоже на AArch64 Linux" else "не установлен или неполный")
            append("\\nPRoot: ")
            append(if (prootReady) "найден" else "не включён в APK")
            append("\\nПуть PRoot: ")
            append(proot.absolutePath)
            if (rootfs.isDirectory && !rootfsReady) {
                append("\\nНе найдены обязательные файлы /usr/bin/env и /lib/ld-linux-aarch64.so.1")
            }
        }
        return Status(rootfsReady, prootReady, "arm64-v8a", details)
    }

    /** Fixed smoke command; every argument is passed separately, never through a shell. */
    fun runSmokeTest(timeoutSeconds: Long = 8): CommandResult {
        val status = inspect()
        check(status.canLaunch) { "Linux Runtime не готов: ${status.details}" }

        val command = listOf(
            proot.absolutePath, "--kill-on-exit", "-0",
            "-r", rootfs.absolutePath, "-w", "/", "/usr/bin/uname", "-m"
        )
        val process = ProcessBuilder(command)
            .directory(appContext.filesDir)
            .redirectErrorStream(false)
            .apply {
                environment().clear()
                environment()["HOME"] = "/root"
                environment()["PATH"] = "/usr/bin:/bin"
                environment()["LANG"] = "C"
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

        if (!process.waitFor(timeoutSeconds, TimeUnit.SECONDS)) {
            process.destroy()
            if (!process.waitFor(500, TimeUnit.MILLISECONDS)) process.destroyForcibly()
            outReader.join(500)
            errReader.join(500)
            throw IllegalStateException("Linux smoke test превысил лимит ${timeoutSeconds}s")
        }
        outReader.join(1000)
        errReader.join(1000)
        return CommandResult(process.exitValue(), stdout.toString(), stderr.toString())
    }
}
