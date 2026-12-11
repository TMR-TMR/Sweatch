package app.sweatch.android

import android.app.Application

class SweatchApplication : Application() {
    override fun onCreate() {
        super.onCreate()
        SweatchLog.write(this, "Приложение запущено")
        val previous = Thread.getDefaultUncaughtExceptionHandler()
        Thread.setDefaultUncaughtExceptionHandler { thread, error ->
            SweatchLog.write(this, "НЕОБРАБОТАННОЕ ИСКЛЮЧЕНИЕ в потоке ${thread.name}", error)
            previous?.uncaughtException(thread, error)
        }
    }
}
