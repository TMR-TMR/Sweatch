package app.sweatch.android

import android.content.Context
import android.system.Os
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
    private val nativeDir = File(appContext.applicationInfo.nativeLibraryDir)
    private val proot = File(nativeDir, "libproot.so")
    // Ship PRoot's freestanding guest ELF loader as an installed native library.
    // This avoids execve() of a temporary executable from app cache on Android.
    private val prootLoader = File(nativeDir, "libprootloader.so")
    private val nativeProbe = File(nativeDir, "libnativeprobe.so")
    private val tallocProbe = File(nativeDir, "libtallocprobe.so")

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
        val activeLoader = if (loader.isFile) loader else mergedUsrLoader
        val rootfsReady = rootfs.isDirectory && rootfsShell.isFile && rootfsShell.canExecute() &&
            activeLoader.isFile && activeLoader.canExecute()
        val probesReady = isArm64Elf(nativeProbe) && nativeProbe.canExecute() &&
            isArm64Elf(tallocProbe) && tallocProbe.canExecute()
        val prootReady = isArm64Elf(proot) && proot.canExecute() &&
            isArm64Elf(prootLoader) && prootLoader.canExecute() && probesReady
        val details = buildString {
            append("Rootfs: ")
            append(if (rootfsReady) "AArch64 Linux, env и loader исполняемые" else "неполный или отсутствуют execute-права")
            append("\n/usr/bin/env: ")
            append(if (rootfsShell.isFile) {
                val mode = runCatching { Os.stat(rootfsShell.absolutePath).st_mode and 0x1ff }.getOrNull()
                "exists, canExecute=${rootfsShell.canExecute()}, mode=${mode?.toString(8) ?: "unknown"}"
            } else "missing")
            append("\nDynamic loader: ")
            append(if (activeLoader.isFile) "exists, canExecute=${activeLoader.canExecute()}" else "missing")
            append("\nPRoot: ")
            append(if (prootReady) "PRoot, freestanding loader, talloc и диагностические пробы найдены" else "неполный native payload (PRoot/loader/talloc/probes)")
            append("\nPRoot guest loader: ")
            append(if (prootLoader.isFile) "exists, canExecute=${prootLoader.canExecute()}" else "missing")
            append("\nПуть PRoot: ")
            append(proot.absolutePath)
            if (rootfs.isDirectory && !rootfsReady) {
                append("\nНе найдены обязательные файлы /usr/bin/env и /lib/ld-linux-aarch64.so.1")
            }
        }
        return Status(rootfsReady, prootReady, "arm64-v8a", details)
    }

    /** Report the exact host-side access checks PRoot performs before loading a guest ELF. */
    private fun describeExecPath(file: File): String {
        val canonical = runCatching { file.canonicalPath }.getOrElse { "error: ${it.message}" }
        val symlink = runCatching { java.nio.file.Files.isSymbolicLink(file.toPath()) }.getOrDefault(false)
        val chain = generateSequence(file.absoluteFile) { it.parentFile }.toList().asReversed()
        val entries = chain.map { item ->
            val mode = runCatching { Os.stat(item.absolutePath).st_mode and 0x1ff }.getOrNull()
            val xOk = runCatching { Os.access(item.absolutePath, android.system.OsConstants.X_OK); true }
                .getOrElse { false }
            "${item.absolutePath}: exists=${item.exists()}, dir=${item.isDirectory}, mode=${mode?.toString(8) ?: "unavailable"}, X_OK=$xOk"
        }
        return "canonical=$canonical, symlink=$symlink, canExecute=${file.canExecute()}\n" +
            entries.joinToString("\n")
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
     * Execute one Linux userland command through PRoot.
     * The command and every argument are separate argv entries; no host shell is involved.
     * /sweatch is the shared Android-owned exchange directory.
     */
    fun runCommand(
        argv: List<String>,
        workingDirectory: String = "/",
        extraEnvironment: Map<String, String> = emptyMap(),
        timeoutSeconds: Long = 60,
        stdin: ByteArray? = null,
        bindMounts: List<Pair<String, String>> = emptyList()
    ): CommandResult {
        val status = inspect()
        check(status.canLaunch) { "Linux Runtime не готов: ${status.details}" }
        require(argv.isNotEmpty() && argv.size <= 128) { "Команда должна содержать от 1 до 128 аргументов" }
        val startedAt = System.nanoTime()
        SweatchLog.write(appContext, "PRoot process start: ${argv.first()}; argc=${argv.size}; cwd=$workingDirectory; fd_mounts=${bindMounts.size}")
        require(workingDirectory.startsWith("/") && !workingDirectory.split('/').contains("..")) {
            "Рабочий каталог должен быть абсолютным Linux-путём без .."
        }
        require(timeoutSeconds in 1..3600) { "Тайм-аут должен быть от 1 до 3600 секунд" }
        require(stdin == null || stdin.size <= 1024 * 1024) { "stdin ограничен 1 MiB; большие данные передавай через /sweatch/input" }
        require(argv.all { it.none { ch -> ch.code == 0 } }) { "NUL в аргументах команды" }
        require(argv.sumOf { it.toByteArray(Charsets.UTF_8).size.toLong() } <= 64 * 1024) {
            "Суммарный размер аргументов превышает 64 KiB"
        }
        require(extraEnvironment.size <= 64) { "Слишком много переменных окружения" }
        require(bindMounts.size <= 16) { "Слишком много descriptor bind mounts" }
        bindMounts.forEach { (host, guest) ->
            require(host.startsWith("/") && File(host).exists()) { "Источник bind mount недоступен: $host" }
            require(guest.startsWith("/") && !guest.split("/").contains("..") && !guest.contains(":")) {
                "Некорректный путь назначения bind mount: $guest"
            }
        }
        extraEnvironment.forEach { (key, value) ->
            require(key.matches(Regex("[A-Za-z_][A-Za-z0-9_]{0,127}"))) { "Недопустимое имя переменной окружения" }
            require(value.none { it.code == 0 } && value.length <= 8192) { "Недопустимое значение окружения: " + key }
        }

        val bridgeRoot = File(appContext.filesDir, "bridge")
        val bridgeInput = File(bridgeRoot, "input")
        val bridgeOutput = File(bridgeRoot, "output")
        check(bridgeInput.mkdirs() || bridgeInput.isDirectory)
        check(bridgeOutput.mkdirs() || bridgeOutput.isDirectory)
        val prootTempDir = File(appContext.cacheDir, "proot-tmp")
        check(prootTempDir.mkdirs() || prootTempDir.isDirectory)
        check(prootTempDir.isDirectory && prootTempDir.canWrite()) {
            "Каталог PRoot недоступен для записи: " + prootTempDir.absolutePath
        }

        val command = ArrayList<String>()
        command += proot.absolutePath
        command += listOf("--kill-on-exit", "-0", "-r", rootfs.absolutePath, "-w", workingDirectory)
        command += listOf("-b", bridgeRoot.absolutePath + ":/sweatch")
        bindMounts.forEach { (host, guest) -> command += listOf("-b", "$host:$guest") }
        if (File("/dev").isDirectory) command += listOf("-b", "/dev:/dev")
        if (File("/proc").isDirectory) command += listOf("-b", "/proc:/proc")
        if (File("/sys").isDirectory) command += listOf("-b", "/sys:/sys")
        command += listOf("/usr/bin/env", "-i", "HOME=/root",
            "PATH=/usr/local/sbin:/usr/local/bin:/usr/bin:/bin",
            "LANG=C.UTF-8", "TMPDIR=/tmp", "USER=root", "SHELL=/bin/sh")
        extraEnvironment.forEach { (key, value) -> command += key + "=" + value }
        command += argv

        val process = ProcessBuilder(command)
            .directory(appContext.filesDir)
            .redirectErrorStream(false)
            .apply {
                environment().clear()
                environment()["HOME"] = "/root"
                environment()["PATH"] = "/usr/bin:/bin"
                environment()["LANG"] = "C"
                environment()["TMPDIR"] = prootTempDir.absolutePath
                environment()["PROOT_TMP_DIR"] = prootTempDir.absolutePath
                environment()["PROOT_LOADER"] = prootLoader.absolutePath
            }
            .start()

        val stdout = java.io.ByteArrayOutputStream()
        val stderr = java.io.ByteArrayOutputStream()
        fun drain(stream: java.io.InputStream, target: java.io.ByteArrayOutputStream) {
            stream.use { input ->
                val buffer = ByteArray(16 * 1024)
                while (true) {
                    val count = input.read(buffer)
                    if (count < 0) break
                    synchronized(target) {
                        val remaining = 1024 * 1024 - target.size()
                        if (remaining > 0) target.write(buffer, 0, minOf(count, remaining))
                    }
                }
            }
        }
        val outThread = Thread { drain(process.inputStream, stdout) }.apply { start() }
        val errThread = Thread { drain(process.errorStream, stderr) }.apply { start() }
        val inputThread = Thread {
            process.outputStream.use { output -> if (stdin != null) output.write(stdin) }
        }.apply { start() }

        if (!process.waitFor(timeoutSeconds, TimeUnit.SECONDS)) {
            process.destroy()
            if (!process.waitFor(500, TimeUnit.MILLISECONDS)) process.destroyForcibly()
            outThread.join(1000)
            errThread.join(1000)
            inputThread.join(500)
            val elapsed = (System.nanoTime() - startedAt) / 1_000_000L
            SweatchLog.write(appContext, "PRoot timeout: ${argv.first()}; elapsed=${elapsed}ms")
            return CommandResult(
                124,
                stdout.toString(Charsets.UTF_8.name()),
                stderr.toString(Charsets.UTF_8.name()) + "\nКоманда превысила тайм-аут " + timeoutSeconds + "s"
            )
        }
        inputThread.join(1000)
        outThread.join(1000)
        errThread.join(1000)
        val exitCode = process.exitValue()
        val elapsed = (System.nanoTime() - startedAt) / 1_000_000L
        SweatchLog.write(appContext, "PRoot process finish: ${argv.first()}; exit=$exitCode; elapsed=${elapsed}ms")
        return CommandResult(
            exitCode,
            stdout.toString(Charsets.UTF_8.name()),
            stderr.toString(Charsets.UTF_8.name())
        )
    }

    /**
     * Run a two-stage diagnostic: first verify that the Android linker can start
     * the PRoot executable, then run the guest command with verbose PRoot tracing.
     * This distinguishes a native PRoot crash from a crash in the guest rootfs.
     */
    fun runSmokeTest(timeoutSeconds: Long = 8): CommandResult {
        SweatchLog.write(appContext, "PRoot smoke test started; timeout=${timeoutSeconds}s")
        val status = inspect()
        check(status.canLaunch) { "Linux Runtime не готов: ${status.details}" }
        // Keep these paths in the smoke-test scope for host-side access diagnostics.
        val rootfsShell = File(rootfs, "usr/bin/env")
        val loader = File(rootfs, "lib/ld-linux-aarch64.so.1")
        val mergedUsrLoader = File(rootfs, "usr/lib/ld-linux-aarch64.so.1")
        val activeLoader = if (loader.isFile) loader else mergedUsrLoader

        fun execute(executable: File, args: List<String>, timeout: Long): CommandResult {
            val process = ProcessBuilder(listOf(executable.absolutePath) + args)
                .directory(appContext.filesDir)
                .redirectErrorStream(false)
                .apply {
                    environment().clear()
                    environment()["HOME"] = "/root"
                    environment()["PATH"] = "/usr/bin:/bin"
                    environment()["LANG"] = "C"
                    // PRoot now links talloc statically. Do not leak Android's
                    // nativeLibraryDir into the guest ELF loader.
                    // PRoot uses PROOT_TMP_DIR for its own host-side temporary
                    // files; TMPDIR alone only configures guest programs.
                    val prootTempDir = File(appContext.cacheDir, "proot-tmp")
                    if (!prootTempDir.exists() && !prootTempDir.mkdirs()) {
                        throw IllegalStateException("Не удалось создать временный каталог PRoot: ${prootTempDir.absolutePath}")
                    }
                    if (!prootTempDir.isDirectory || !prootTempDir.canWrite()) {
                        throw IllegalStateException("Каталог PRoot недоступен для записи: ${prootTempDir.absolutePath}")
                    }
                    environment()["TMPDIR"] = prootTempDir.absolutePath
                    environment()["PROOT_TMP_DIR"] = prootTempDir.absolutePath
                    // Execute the freestanding loader from PackageManager's native
                    // library directory instead of creating an executable in cache.
                    environment()["PROOT_LOADER"] = prootLoader.absolutePath
                }
                .start()

            val stdout = StringBuilder()
            val stderr = StringBuilder()
            fun drain(stream: java.io.InputStream, target: StringBuilder) {
                stream.bufferedReader().useLines { lines ->
                    lines.forEach { line ->
                        synchronized(target) {
                            if (target.length < 16 * 1024) target.append(line).append('\n')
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
                throw IllegalStateException("Команда ${executable.name} превысила лимит ${timeout}s")
            }
            outReader.join(1000)
            errReader.join(1000)
            return CommandResult(process.exitValue(), stdout.toString(), stderr.toString())
        }

        val hostProbe = execute(nativeProbe, emptyList(), 3)
        if (hostProbe.exitCode != 0) {
            return CommandResult(
                hostProbe.exitCode,
                hostProbe.stdout,
                "Сбой запуска обычного Android ELF (${nativeProbe.name}); PRoot ещё не запускался.\n" +
                    hostProbe.stderr
            )
        }

        val tallocCheck = execute(tallocProbe, emptyList(), 3)
        if (tallocCheck.exitCode != 0) {
            return CommandResult(
                tallocCheck.exitCode,
                tallocCheck.stdout,
                "Android ELF запускается, но отдельная программа с libtalloc.so падает.\n" +
                    tallocCheck.stderr
            )
        }

        val preflight = execute(proot, listOf("-V"), minOf(timeoutSeconds, 4))
        if (preflight.exitCode != 0) {
            return CommandResult(
                preflight.exitCode,
                preflight.stdout,
                "Обычный Android ELF и libtalloc работают. Падает именно PRoot на этапе -V, до запуска rootfs.\n" +
                    preflight.stderr
            )
        }

        val guest = execute(
            proot,
            listOf(
                "--verbose=9", "--kill-on-exit", "-0",
                "-r", rootfs.absolutePath, "-w", "/",
                "/usr/bin/env", "TMPDIR=/tmp", "/usr/bin/uname", "-m"
            ),
            timeoutSeconds
        )
        return CommandResult(
            guest.exitCode,
            guest.stdout,
            "PRoot preflight: OK (${preflight.stdout.trim()})\n" +
                "Host-side executable access diagnostics:\n/usr/bin/env:\n" +
                describeExecPath(rootfsShell) + "\nDynamic loader:\n" +
                describeExecPath(activeLoader) + "\nPRoot guest loader:\n" +
                describeExecPath(prootLoader) + "\n" + guest.stderr
        )
    }
}
