package app.sweatch.android

import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.Service
import android.content.Context
import android.content.Intent
import android.os.Build
import android.os.IBinder
import android.os.PowerManager
import android.os.SystemClock
import java.util.concurrent.atomic.AtomicBoolean

/** Keeps the rootfs installer alive while the Activity is backgrounded or the screen is off. */
internal class RootfsInstallService : Service() {
    private val prefs by lazy { getSharedPreferences("rootfs_install", MODE_PRIVATE) }
    private val running = AtomicBoolean(false)
    private var wakeLock: PowerManager.WakeLock? = null
    private lateinit var notificationManager: NotificationManager
    private var lastProgressStage: String? = null
    private var lastProgressAt = 0L
    private var lastLogAt = 0L

    override fun onCreate() {
        super.onCreate()
        notificationManager = getSystemService(NOTIFICATION_SERVICE) as NotificationManager
        if (Build.VERSION.SDK_INT >= 26) {
            notificationManager.createNotificationChannel(
                NotificationChannel(CHANNEL_ID, "Установка Linux", NotificationManager.IMPORTANCE_LOW)
            )
        }
    }

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        if (intent?.action == ACTION_START && running.compareAndSet(false, true)) {
            SweatchLog.write(this, "Установка rootfs: запуск службы")
            prefs.edit().putBoolean("running", true).apply()
            startForeground(NOTIFICATION_ID, buildNotification("Подготовка загрузки…", -1))
            acquireWakeLock()
            Thread {
                try {
                    ArchRootfsInstaller(this).install { s ->
                        publish(s.stage, s.message, s.percent ?: -1)
                    }
                    SweatchLog.write(this, "Установка rootfs завершена успешно")
                    publish("done", "Arch Linux ARM64 установлен. Можно запускать Linux smoke test.", 100)
                } catch (e: Exception) {
                    SweatchLog.write(this, "Установка rootfs завершилась ошибкой", e)
                    publish("error", "Установка не завершена: ${e.message ?: e.javaClass.simpleName}", -1)
                } catch (t: Throwable) {
                    SweatchLog.write(this, "Критическая ошибка во время установки rootfs", t)
                    runCatching {
                        publish("error", "Критическая ошибка: ${t.javaClass.simpleName}: ${t.message ?: "без описания"}", -1)
                    }
                    // Keep the host app alive after a LinkageError from the installer.
                } finally {
                    releaseWakeLock()
                    running.set(false)
                    prefs.edit().putBoolean("running", false).apply()
                    stopForeground(STOP_FOREGROUND_REMOVE)
                    stopSelf(startId)
                }
            }.start()
        }
        return START_NOT_STICKY
    }

    private fun acquireWakeLock() {
        val manager = getSystemService(POWER_SERVICE) as PowerManager
        wakeLock = manager.newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "Sweatch:RootfsInstall").apply {
            setReferenceCounted(false)
            acquire(6L * 60L * 60L * 1000L)
        }
    }

    private fun releaseWakeLock() {
        runCatching { if (wakeLock?.isHeld == true) wakeLock?.release() }
        wakeLock = null
    }

    private fun publish(stage: String, message: String, percent: Int) {
        // Stream callbacks may arrive every 128 KiB. Throttle UI and notification
        // updates to avoid flooding Android while extracting a multi-gigabyte tar.
        val now = SystemClock.elapsedRealtime()
        val stageChanged = stage != lastProgressStage
        val terminal = stage == "done" || stage == "error"
        if (!stageChanged && !terminal && now - lastProgressAt < 1_000L) return
        lastProgressStage = stage
        lastProgressAt = now
        if (stageChanged || terminal || now - lastLogAt >= 15_000L) {
            SweatchLog.write(this, "Rootfs [$stage] $message ${if (percent >= 0) "($percent%)" else ""}")
            lastLogAt = now
        }
        prefs.edit().putString("stage", stage).putString("message", message)
            .putInt("percent", percent).apply()
        notificationManager.notify(NOTIFICATION_ID, buildNotification(message, percent))
        sendBroadcast(Intent(ACTION_PROGRESS).setPackage(packageName)
            .putExtra(EXTRA_STAGE, stage).putExtra(EXTRA_MESSAGE, message)
            .putExtra(EXTRA_PERCENT, percent))
    }

    private fun buildNotification(message: String, percent: Int): Notification {
        val builder = if (Build.VERSION.SDK_INT >= 26) Notification.Builder(this, CHANNEL_ID)
            else Notification.Builder(this)
        builder.setSmallIcon(android.R.drawable.stat_sys_download)
            .setContentTitle("Sweatch · Linux ARM64")
            .setContentText(message)
            .setOngoing(true)
            .setOnlyAlertOnce(true)
        if (percent >= 0) builder.setProgress(100, percent, false) else builder.setProgress(0, 0, true)
        return builder.build()
    }

    override fun onDestroy() {
        releaseWakeLock()
        super.onDestroy()
    }

    override fun onBind(intent: Intent?): IBinder? = null

    companion object {
        const val ACTION_START = "app.sweatch.android.action.ROOTFS_START"
        const val ACTION_PROGRESS = "app.sweatch.android.action.ROOTFS_PROGRESS"
        const val EXTRA_STAGE = "stage"
        const val EXTRA_MESSAGE = "message"
        const val EXTRA_PERCENT = "percent"
        private const val CHANNEL_ID = "rootfs_install"
        private const val NOTIFICATION_ID = 8403

        fun isRunning(context: Context): Boolean =
            context.getSharedPreferences("rootfs_install", Context.MODE_PRIVATE).getBoolean("running", false)
    }
}
