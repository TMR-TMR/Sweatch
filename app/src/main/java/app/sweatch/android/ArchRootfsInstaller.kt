package app.sweatch.android

import android.content.Context
import android.system.ErrnoException
import android.system.Os
import android.system.OsConstants
import org.apache.commons.compress.archivers.tar.TarArchiveInputStream
import org.apache.commons.compress.compressors.gzip.GzipCompressorInputStream
import org.bouncycastle.openpgp.PGPCompressedData
import org.bouncycastle.openpgp.PGPObjectFactory
import org.bouncycastle.openpgp.PGPPublicKey
import org.bouncycastle.openpgp.PGPSignature
import org.bouncycastle.openpgp.PGPPublicKeyRingCollection
import org.bouncycastle.openpgp.PGPSignatureList
import org.bouncycastle.openpgp.operator.jcajce.JcaKeyFingerprintCalculator
import org.bouncycastle.openpgp.operator.jcajce.JcaPGPContentVerifierBuilderProvider
import org.bouncycastle.jce.provider.BouncyCastleProvider
import java.io.BufferedInputStream
import java.io.File
import java.io.FileInputStream
import java.io.FileOutputStream
import java.net.HttpURLConnection
import java.net.URL
import java.security.Security

/** Progress snapshot emitted by the rootfs installer. Percent is null for indeterminate phases. */
internal data class RootfsInstallProgress(val stage: String, val message: String, val percent: Int?)

/** Signed, staged installer for the official Arch Linux ARM64 root filesystem. */
internal class ArchRootfsInstaller(context: Context) {
    private val app = context.applicationContext
    private val runtimeDir = File(app.filesDir, "runtime")
    private val destination = File(runtimeDir, "arch-arm64")
    private val fingerprint = "68B3537F39A313B3E574D06777193F152BDBE6A6"
    // Arch Linux ARM documents HTTP for its rootfs image. Start with the GeoIP endpoint,
    // which redirects to a nearby mirror, then fall back across official regional mirrors.
    // The archive is never extracted until its signature matches the pinned OpenPGP key.
    private val archivePath = "/os/ArchLinuxARM-aarch64-latest.tar.gz"
    private val mirrorHosts = listOf(
        // Official GeoIP rootfs endpoint first; regional mirrors are fallbacks.
        "os.archlinuxarm.org", "de3.mirror.archlinuxarm.org",
        "de.mirror.archlinuxarm.org", "de4.mirror.archlinuxarm.org",
        "dk.mirror.archlinuxarm.org", "fr.mirror.archlinuxarm.org",
        "gr.mirror.archlinuxarm.org", "hu.mirror.archlinuxarm.org",
        "eu.mirror.archlinuxarm.org", "mi.us.mirror.archlinuxarm.org",
        "ca.us.mirror.archlinuxarm.org", "fl.us.mirror.archlinuxarm.org",
        "nj.us.mirror.archlinuxarm.org", "tw2.mirror.archlinuxarm.org",
        "tw.mirror.archlinuxarm.org"
    )
    private val keyUrl = "https://keyserver.ubuntu.com/pks/lookup?op=get&search=0x$fingerprint"
    private val maxDownload = 3L * 1024 * 1024 * 1024
    private val maxExpanded = 8L * 1024 * 1024 * 1024
    private val maxEntries = 600_000

    fun install(progress: (RootfsInstallProgress) -> Unit) {
        check(runtimeDir.mkdirs() || runtimeDir.isDirectory)
        val work = File(runtimeDir, "install-${System.currentTimeMillis()}")
        check(work.mkdirs())
        // Keep the downloaded archive/signature pair across installer retries.
        // A missing runtime dependency must not force another ~800 MiB download.
        val archive = File(runtimeDir, "rootfs-pending.tar.gz")
        val signature = File(runtimeDir, "rootfs-pending.tar.gz.sig")
        val cacheMarker = File(runtimeDir, "rootfs-pending.complete")
        val staging = File(runtimeDir, "arch-arm64.staging")
        try {
            val cachedPair = cacheMarker.isFile && archive.isFile && archive.length() > 0 &&
                signature.isFile && signature.length() > 0
            if (cachedPair) {
                progress(RootfsInstallProgress("download", "Используется ранее скачанный архив (" + human(archive.length()) + ")", 100))
            } else {
                archive.delete()
                signature.delete()
                cacheMarker.delete()
                progress(RootfsInstallProgress("download", "Подключение к ближайшему зеркалу…", 0))
                val selectedMirror = downloadFromMirrors(archive, progress)
                progress(RootfsInstallProgress("signature", "Загрузка подписи с того же зеркала…", null))
                download("$selectedMirror$archivePath.sig", signature) { got, total ->
                    progress(RootfsInstallProgress("signature", "Загрузка PGP-подписи: " + human(got), null))
                }
                check(archive.length() > 0 && signature.length() > 0) { "Архив или PGP-подпись пусты" }
                cacheMarker.writeText("download complete")
            }
            progress(RootfsInstallProgress("verify", "Проверка PGP-подписи…", null))
            try {
                verifySignature(archive, signature)
            } catch (e: SecurityException) {
                archive.delete()
                signature.delete()
                cacheMarker.delete()
                throw e
            }
            progress(RootfsInstallProgress("extract", "Подпись подтверждена. Распаковка rootfs…", null))
            deleteTree(staging)
            check(staging.mkdirs())
            extract(archive, staging) { done -> progress(RootfsInstallProgress("extract", "Распаковка: ${human(done)} обработано", null)) }
            check(File(staging, "usr/bin/env").isFile) { "В архиве отсутствует /usr/bin/env" }
            check(File(staging, "lib/ld-linux-aarch64.so.1").exists() ||
                File(staging, "usr/lib/ld-linux-aarch64.so.1").exists()) {
                "В архиве отсутствует AArch64 dynamic loader"
            }
            progress(RootfsInstallProgress("activate", "Активация rootfs…", null))
            val backup = File(runtimeDir, "arch-arm64.previous")
            deleteTree(backup)
            if (destination.exists()) check(destination.renameTo(backup))
            if (!staging.renameTo(destination)) {
                if (backup.exists()) backup.renameTo(destination)
                error("Не удалось активировать новый rootfs")
            }
            deleteTree(backup)
            archive.delete()
            signature.delete()
            cacheMarker.delete()
            progress(RootfsInstallProgress("done", "Arch Linux ARM64 установлен", 100))
        } catch (e: Exception) {
            deleteTree(staging)
            throw e
        } finally {
            deleteTree(work)
        }
    }

    private fun downloadFromMirrors(
        file: File,
        progress: (RootfsInstallProgress) -> Unit
    ): String {
        val failures = mutableListOf<String>()
        for ((index, host) in mirrorHosts.withIndex()) {
            val base = "http://$host"
            file.delete()
            progress(RootfsInstallProgress(
                "download",
                "Зеркало ${index + 1}/${mirrorHosts.size}: $host",
                0
            ))
            try {
                val finalUrl = download("$base$archivePath", file) { got, total ->
                    val percent = if (total > 0) ((got * 100L) / total).toInt().coerceIn(0, 100) else null
                    val suffix = if (total > 0) " / ${human(total)}" else ""
                    progress(RootfsInstallProgress(
                        "download",
                        "Загрузка: ${human(got)}$suffix · $host",
                        percent
                    ))
                }
                return finalUrl.removeSuffix(archivePath)
            } catch (e: Exception) {
                file.delete()
                failures += "$host: ${e.message ?: e.javaClass.simpleName}"
            }
        }
        throw IllegalStateException(
            "Не удалось загрузить rootfs ни с одного официального зеркала. " +
                failures.take(5).joinToString(" | ")
        )
    }

    private fun download(url: String, file: File, progress: (Long, Long) -> Unit): String {
        val c = URL(url).openConnection() as HttpURLConnection
        try {
            c.connectTimeout = 20_000
            c.readTimeout = 60_000
            c.instanceFollowRedirects = true
            c.setRequestProperty("User-Agent", "Sweatch-LinuxRuntime/0.1")
            check(c.responseCode in 200..299) { "HTTP ${c.responseCode} при загрузке" }
            val declared = c.contentLengthLong
            check(declared <= maxDownload) { "Файл больше лимита 3 GiB" }
            c.inputStream.use { input ->
                FileOutputStream(file).use { output ->
                    val buffer = ByteArray(128 * 1024)
                    var total = 0L
                    while (true) {
                        val n = input.read(buffer)
                        if (n < 0) break
                        total += n
                        check(total <= maxDownload) { "Загрузка превысила лимит 3 GiB" }
                        output.write(buffer, 0, n)
                        progress(total, declared)
                    }
                    output.fd.sync()
                }
            }
            check(file.length() > 0)
            return c.url.toString()
        } finally { c.disconnect() }
    }

    private fun verifySignature(data: File, signatureFile: File) {
        // Android ships a platform provider also named "BC". It can shadow the
        // bundled full Bouncy Castle provider and lacks algorithms required by
        // OpenPGP (notably SHA-512 on some Android releases). Replace that provider
        // when it is not the bundled implementation or lacks SHA-512.
        val currentBc = Security.getProvider("BC")
        val bundledBcClass = BouncyCastleProvider::class.java.name
        if (currentBc == null ||
            currentBc.javaClass.name != bundledBcClass ||
            currentBc.getService("MessageDigest", "SHA-512") == null
        ) {
            Security.removeProvider("BC")
            Security.insertProviderAt(BouncyCastleProvider(), 1)
        }
        check(Security.getProvider("BC")?.getService("MessageDigest", "SHA-512") != null) {
            "Bouncy Castle provider does not expose SHA-512"
        }
        val keyConn = URL(keyUrl).openConnection() as HttpURLConnection
        val keyBytes = try {
            keyConn.connectTimeout = 15_000
            keyConn.readTimeout = 30_000
            keyConn.instanceFollowRedirects = true
            check(keyConn.responseCode in 200..299) { "Не удалось получить публичный ключ" }
            keyConn.inputStream.use { it.readBytes() }
        } finally { keyConn.disconnect() }
        val keyDecoder = org.bouncycastle.openpgp.PGPUtil.getDecoderStream(keyBytes.inputStream())
        val rings = PGPPublicKeyRingCollection(keyDecoder, JcaKeyFingerprintCalculator())
        var key: PGPPublicKey? = null
        val ringIterator = rings.keyRings
        while (ringIterator.hasNext() && key == null) {
            val publicKeys = ringIterator.next().publicKeys
            while (publicKeys.hasNext()) {
                val candidate = publicKeys.next()
                val candidateFingerprint = candidate.fingerprint.joinToString("") { b -> "%02X".format(b) }
                if (candidate.isMasterKey && candidateFingerprint == fingerprint) { key = candidate; break }
            }
        }
        val trustedKey = key ?: throw SecurityException("Fingerprint ключа Arch Linux ARM не совпадает")
        val sigDecoder = org.bouncycastle.openpgp.PGPUtil.getDecoderStream(FileInputStream(signatureFile))
        var factory = PGPObjectFactory(sigDecoder, JcaKeyFingerprintCalculator())
        var packet = factory.nextObject()
        if (packet is PGPCompressedData) {
            factory = PGPObjectFactory(packet.dataStream, JcaKeyFingerprintCalculator())
            packet = factory.nextObject()
        }
        val candidates: List<PGPSignature> = when (packet) {
            is PGPSignatureList -> (0 until packet.size()).map { packet.get(it) }
            is PGPSignature -> listOf(packet)
            else -> error("Неподдерживаемый формат PGP-подписи")
        }
        val sig = candidates.firstOrNull { it.keyID == trustedKey.keyID }
        val verifiedSignature = sig ?: throw SecurityException("Подпись создана другим ключом")
        verifiedSignature.init(JcaPGPContentVerifierBuilderProvider().setProvider("BC"), trustedKey)
        FileInputStream(data).use { input ->
            val buffer = ByteArray(128 * 1024)
            while (true) {
                val n = input.read(buffer)
                if (n < 0) break
                verifiedSignature.update(buffer, 0, n)
            }
        }
        check(verifiedSignature.verify()) { "PGP-подпись rootfs недействительна" }
    }

    private fun extract(archive: File, stage: File, progress: (Long) -> Unit) {
        // Use the same lexical absolute path basis as ensureNoSymlinkParents().
        // canonicalFile may resolve Android's /data/user/0 -> /data/data alias,
        // while parent.toAbsolutePath() does not, causing valid paths to fail.
        val base = stage.toPath().toAbsolutePath().normalize()
        var expanded = 0L
        var entries = 0
        val directoryModes = linkedMapOf<File, Int>()
        TarArchiveInputStream(GzipCompressorInputStream(BufferedInputStream(FileInputStream(archive)))).use { tar ->
            while (true) {
                val e = tar.nextTarEntry ?: break
                entries++
                check(entries <= maxEntries) { "Слишком много записей в tar" }
                val rel = normalize(e.name) ?: continue
                val out = File(stage, rel)
                val parent = out.parentFile ?: stage
                ensureNoSymlinkParents(stage, parent)
                val parentPath = parent.toPath().toAbsolutePath().normalize()
                check(parentPath.startsWith(base)) {
                    "Путь записи вышел за пределы staging: entry=${e.name}, parent=$parentPath, base=$base"
                }
                when {
                    e.isDirectory -> {
                        if (!out.exists()) check(out.mkdirs())
                        check(out.isDirectory && !java.nio.file.Files.isSymbolicLink(out.toPath()))
                        // Apply directory modes only after extraction: restrictive modes
                        // (for example /root = 0700) must not block later archive entries.
                        directoryModes[out] = e.mode and 0x1ff
                    }
                    e.isSymbolicLink -> {
                        if (out.exists() || java.nio.file.Files.isSymbolicLink(out.toPath())) out.delete()
                        Os.symlink(e.linkName, out.absolutePath)
                    }
                    e.isLink -> {
                        val linkRel = normalize(e.linkName) ?: error("Пустая hardlink-цель")
                        val target = File(stage, linkRel)
                        ensureNoSymlinkParents(stage, target.parentFile ?: stage)
                        check(target.isFile && !java.nio.file.Files.isSymbolicLink(target.toPath())) {
                            "Hardlink-цель отсутствует или является symlink: ${e.linkName}"
                        }
                        check(!out.exists() && !java.nio.file.Files.isSymbolicLink(out.toPath())) {
                            "Hardlink конфликтует с существующим путём: $rel"
                        }
                        if (!parent.exists()) check(parent.mkdirs())
                        try {
                            Os.link(target.absolutePath, out.absolutePath)
                        } catch (linkError: ErrnoException) {
                            // Android app-private filesystems may deny hard links.
                            // Materialize the tar hard link as a regular file while
                            // preserving path checks and the expanded-size limit.
                            val fallbackErrnos = setOf(
                                OsConstants.EACCES, OsConstants.EPERM, OsConstants.EXDEV,
                                OsConstants.ENOSYS, OsConstants.EOPNOTSUPP
                            )
                            if (linkError.errno !in fallbackErrnos) throw linkError
                            val expected = target.length()
                            check(expected >= 0 && expanded + expected <= maxExpanded) {
                                "Копирование hardlink превысит лимит rootfs 8 GiB"
                            }
                            var copied = 0L
                            FileInputStream(target).use { input ->
                                FileOutputStream(out).use { output ->
                                    val buffer = ByteArray(128 * 1024)
                                    while (true) {
                                        val n = input.read(buffer)
                                        if (n < 0) break
                                        copied += n
                                        check(expanded + copied <= maxExpanded) {
                                            "Копирование hardlink превысило лимит rootfs 8 GiB"
                                        }
                                        output.write(buffer, 0, n)
                                        progress(expanded + copied)
                                    }
                                    output.fd.sync()
                                }
                            }
                            check(copied == expected) {
                                "Не удалось полностью скопировать hardlink-цель: ${e.linkName}"
                            }
                            expanded += copied
                            val targetMode = Os.stat(target.absolutePath).st_mode and 0x1ff
                            Os.chmod(out.absolutePath, targetMode)
                            check((Os.stat(out.absolutePath).st_mode and 0x1ff) == targetMode) {
                                "Не удалось сохранить права hardlink: $rel"
                            }
                        }
                    }
                    e.isFile -> {
                        check(!java.nio.file.Files.isSymbolicLink(out.toPath())) { "Файл архива конфликтует с symlink" }
                        check(e.size >= 0 && expanded + e.size <= maxExpanded) { "Rootfs превышает лимит 8 GiB" }
                        if (!parent.exists()) check(parent.mkdirs())
                        FileOutputStream(out).use { output ->
                            val buffer = ByteArray(128 * 1024)
                            var remaining = e.size
                            while (remaining > 0) {
                                val n = tar.read(buffer, 0, minOf(buffer.size.toLong(), remaining).toInt())
                                check(n > 0) { "Обрезанный файл в tar: $rel" }
                                output.write(buffer, 0, n)
                                remaining -= n
                                expanded += n
                                progress(expanded)
                            }
                            output.fd.sync()
                        }
                        Os.chmod(out.absolutePath, e.mode and 0x1ff)
                        val actualMode = Os.stat(out.absolutePath).st_mode and 0x1ff
                        check(actualMode == (e.mode and 0x1ff)) {
                            "Не удалось сохранить права файла $rel: tar=${(e.mode and 0x1ff).toString(8)}, fs=${actualMode.toString(8)}"
                        }
                    }
                    else -> Unit
                }
            }
        }
        // Restore directory permissions after all children have been written.
        directoryModes.entries.sortedByDescending { it.key.toPath().nameCount }.forEach { (dir, mode) ->
            Os.chmod(dir.absolutePath, mode)
            val actualMode = Os.stat(dir.absolutePath).st_mode and 0x1ff
            check(actualMode == mode) {
                "Не удалось сохранить права каталога ${dir.relativeTo(stage)}: tar=${mode.toString(8)}, fs=${actualMode.toString(8)}"
            }
        }
        // Preserve executable/search bits for the first guest ELF and its loader.
        val env = File(stage, "usr/bin/env")
        ensureExecutable(env, "/usr/bin/env")
        val loader = listOf(File(stage, "lib/ld-linux-aarch64.so.1"),
            File(stage, "usr/lib/ld-linux-aarch64.so.1")).firstOrNull { it.isFile }
            ?: error("В rootfs отсутствует AArch64 dynamic loader")
        ensureExecutable(loader, loader.relativeTo(stage).invariantSeparatorsPath)
        listOf(stage, File(stage, "usr"), File(stage, "usr/bin"), loader.parentFile).distinct().forEach { dir ->
            val mode = Os.stat(dir.absolutePath).st_mode and 0x1ff
            val searchable = mode or 0x49
            if (searchable != mode) Os.chmod(dir.absolutePath, searchable)
            check((Os.stat(dir.absolutePath).st_mode and 0x49) == 0x49) {
                "Каталог rootfs недоступен для поиска: ${dir.relativeTo(stage)}"
            }
        }
        check(env.canExecute()) {
            "Файл /usr/bin/env не исполняемый после распаковки (mode=${(Os.stat(env.absolutePath).st_mode and 0x1ff).toString(8)})"
        }
        check(loader.canExecute()) {
            "Dynamic loader не исполняемый после распаковки: ${loader.relativeTo(stage)}"
        }
    }

    private fun ensureExecutable(file: File, guestPath: String) {
        check(file.isFile) { "В rootfs отсутствует $guestPath" }
        val mode = Os.stat(file.absolutePath).st_mode and 0x1ff
        val executableMode = mode or 0x49
        if (executableMode != mode) Os.chmod(file.absolutePath, executableMode)
        val actual = Os.stat(file.absolutePath).st_mode and 0x1ff
        check((actual and 0x49) == 0x49) {
            "Не удалось выставить execute-биты для $guestPath: mode=${actual.toString(8)}"
        }
    }

    private fun normalize(raw: String): String? {
        val name = raw.replace('\\', '/').removePrefix("./").trimEnd('/')
        if (name.isEmpty() || name == ".") return null
        val parts = name.split('/')
        if (name.startsWith('/') || parts.any { it == ".." || it.isEmpty() }) {
            throw SecurityException("Небезопасный путь в архиве: $raw")
        }
        return parts.joinToString(File.separator)
    }

    private fun ensureNoSymlinkParents(base: File, parent: File) {
        val basePath = base.toPath().toAbsolutePath().normalize()
        val targetPath = parent.toPath().toAbsolutePath().normalize()
        check(targetPath.startsWith(basePath)) { "Путь распаковки вышел за пределы rootfs" }
        var cursor = base
        for (part in basePath.relativize(targetPath)) {
            cursor = File(cursor, part.toString())
            check(!java.nio.file.Files.isSymbolicLink(cursor.toPath())) { "Распаковка через symlink запрещена" }
        }
    }

    private fun deleteTree(f: File) {
        if (!f.exists() && !java.nio.file.Files.isSymbolicLink(f.toPath())) return
        if (f.isDirectory && !java.nio.file.Files.isSymbolicLink(f.toPath())) f.listFiles()?.forEach(::deleteTree)
        f.delete()
    }

    private fun human(bytes: Long): String {
        var n = bytes.toDouble()
        val units = arrayOf("B", "KiB", "MiB", "GiB")
        var i = 0
        while (n >= 1024 && i < units.lastIndex) { n /= 1024; i++ }
        return "%.1f %s".format(n, units[i])
    }
}
