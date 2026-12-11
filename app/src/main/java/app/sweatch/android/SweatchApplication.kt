package app.sweatch.android

import android.app.Application
import android.os.Build

class SweatchApplication : Application() {
    override fun onCreate() {
        super.onCreate()
        val appVersion = runCatching { packageManager.getPackageInfo(packageName, 0).versionName ?: "unknown" }.getOrDefault("unknown")
        SweatchLog.write(this, "Запуск Sweatch $appVersion; Android ${Build.VERSION.RELEASE} API ${Build.VERSION.SDK_INT}; ${Build.MANUFACTURER} ${Build.MODEL}")
        val previous = Thread.getDefaultUncaughtExceptionHandler()
        Thread.setDefaultUncaughtExceptionHandler { thread, error ->
            SweatchLog.write(this, "НЕОБРАБОТАННОЕ ИСКЛЮЧЕНИЕ в потоке ${thread.name}", error)
            previous?.uncaughtException(thread, error)
        }
    }
}
