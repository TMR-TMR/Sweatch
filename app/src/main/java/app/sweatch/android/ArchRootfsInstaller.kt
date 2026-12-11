package app.sweatch.android

import android.content.Context
import android.system.Os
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

/** Signed, staged installer for the official Arch Linux ARM64 root filesystem. */
internal class ArchRootfsInstaller(context: Context) {
    private val app = context.applicationContext
    private val runtimeDir = File(app.filesDir, "runtime")
    private val destination = File(runtimeDir, "arch-arm64")
    private val fingerprint = "68B3537F39A313B3E574D06777193F152BDBE6A6"
    // The official Arch Linux ARM download endpoint has a TLS certificate that does not cover
    // os.archlinuxarm.org. Use its documented HTTP URL; the archive is authenticated below
    // against the pinned Arch Linux ARM OpenPGP signing-key fingerprint before extraction.
    private val archiveUrl = "http://os.archlinuxarm.org/os/ArchLinuxARM-aarch64-latest.tar.gz"
    private val signatureUrl = "$archiveUrl.sig"
    private val keyUrl = "https://keyserver.ubuntu.com/pks/lookup?op=get&search=0x$fingerprint"
    private val maxDownload = 3L * 1024 * 1024 * 1024
    private val maxExpanded = 8L * 1024 * 1024 * 1024
    private val maxEntries = 600_000

    fun install(progress: (String) -> Unit) {
        check(runtimeDir.mkdirs() || runtimeDir.isDirectory)
        val work = File(runtimeDir, "install-${System.currentTimeMillis()}")
        check(work.mkdirs())
        val archive = File(work, "rootfs.tar.gz")
        val signature = File(work, "rootfs.tar.gz.sig")
        val staging = File(runtimeDir, "arch-arm64.staging")
        try {
            progress("Загрузка Arch Linux ARM64…")
            download(archiveUrl, archive) { got, total ->
                progress("Загрузка rootfs: ${human(got)}" + if (total > 0) " / ${human(total)}" else "")
            }
            download(signatureUrl, signature) { _, _ -> }
            progress("Проверка PGP-подписи…")
            verifySignature(archive, signature)
            progress("Подпись подтверждена. Распаковка…")
            deleteTree(staging)
            check(staging.mkdirs())
            extract(archive, staging) { done -> progress("Распаковка: ${human(done)}") }
            check(File(staging, "usr/bin/env").isFile) { "В архиве отсутствует /usr/bin/env" }
            check(File(staging, "lib/ld-linux-aarch64.so.1").exists() ||
                File(staging, "usr/lib/ld-linux-aarch64.so.1").exists()) {
                "В архиве отсутствует AArch64 dynamic loader"
            }
            progress("Активация rootfs…")
            val backup = File(runtimeDir, "arch-arm64.previous")
            deleteTree(backup)
            if (destination.exists()) check(destination.renameTo(backup))
            if (!staging.renameTo(destination)) {
                if (backup.exists()) backup.renameTo(destination)
                error("Не удалось активировать новый rootfs")
            }
            deleteTree(backup)
            progress("Arch Linux ARM64 установлен")
        } catch (e: Exception) {
            deleteTree(staging)
            throw e
        } finally {
            deleteTree(work)
        }
    }

    private fun download(url: String, file: File, progress: (Long, Long) -> Unit) {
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
        } finally { c.disconnect() }
    }

    private fun verifySignature(data: File, signatureFile: File) {
        if (Security.getProvider("BC") == null) Security.addProvider(BouncyCastleProvider())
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
        val base = stage.canonicalFile.toPath()
        var expanded = 0L
        var entries = 0
        TarArchiveInputStream(GzipCompressorInputStream(BufferedInputStream(FileInputStream(archive)))).use { tar ->
            while (true) {
                val e = tar.nextTarEntry ?: break
                entries++
                check(entries <= maxEntries) { "Слишком много записей в tar" }
                val rel = normalize(e.name) ?: continue
                val out = File(stage, rel)
                val parent = out.parentFile ?: stage
                ensureNoSymlinkParents(stage, parent)
                check(parent.toPath().toAbsolutePath().normalize().startsWith(base))
                when {
                    e.isDirectory -> {
                        if (!out.exists()) check(out.mkdirs())
                        check(out.isDirectory && !java.nio.file.Files.isSymbolicLink(out.toPath()))
                    }
                    e.isSymbolicLink -> {
                        if (out.exists() || java.nio.file.Files.isSymbolicLink(out.toPath())) out.delete()
                        Os.symlink(e.linkName, out.absolutePath)
                    }
                    e.isLink -> {
                        val linkRel = normalize(e.linkName) ?: error("Пустая hardlink-цель")
                        val target = File(stage, linkRel)
                        ensureNoSymlinkParents(stage, target.parentFile ?: stage)
                        check(target.isFile && !java.nio.file.Files.isSymbolicLink(target.toPath()))
                        Os.link(target.absolutePath, out.absolutePath)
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
                        runCatching { Os.chmod(out.absolutePath, e.mode and 0x1ff) }
                    }
                    else -> Unit
                }
            }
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
