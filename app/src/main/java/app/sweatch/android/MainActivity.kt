package app.sweatch.android

import android.app.Activity
import android.content.BroadcastReceiver
import android.content.ClipData
import android.content.ClipboardManager
import android.content.Intent
import android.content.IntentFilter
import android.os.Build
import android.database.Cursor
import android.graphics.Color
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.net.Uri
import android.os.Bundle
import android.os.ParcelFileDescriptor
import android.os.Process
import android.system.Os
import android.system.OsConstants
import android.provider.DocumentsContract
import android.provider.OpenableColumns
import android.view.Gravity
import android.view.View
import android.view.ViewGroup
import android.view.WindowManager
import android.view.animation.DecelerateInterpolator
import android.widget.Button
import android.widget.EditText
import android.widget.FrameLayout
import android.widget.GridLayout
import android.widget.LinearLayout
import android.widget.ProgressBar
import android.widget.ScrollView
import android.widget.TextView
import android.widget.Toast
import java.io.ByteArrayOutputStream
import javax.crypto.Cipher
import javax.crypto.spec.SecretKeySpec
import kotlin.math.max

class MainActivity : Activity() {
    private lateinit var root: LinearLayout
    private lateinit var body: FrameLayout
    private lateinit var status: TextView
    private val prefs by lazy { getSharedPreferences("sweatch_settings", MODE_PRIVATE) }
    private var currentScreen = "welcome"
    private var selectedTheme = "Liquid Glass"
    private val games = mutableListOf<GameEntry>()
    // Kept open while NativeActivity (same app process) consumes /proc/<pid>/fd/N.
    private var activeGameDescriptor: ParcelFileDescriptor? = null
    private var activeGameLink: java.io.File? = null
    private var nexiumLaunchInProgress = false
    private var lastLoggedInstallStage: String? = null
    private var lastLoggedInstallPercent = -10
    private val linuxRuntime by lazy { LinuxRuntimeManager(this) }
    private val hybridBridge by lazy {
        HybridCommandBridge(this).apply {
            registerAndroidHandler("android.vulkan.probe") { args ->
                if (args.isNotEmpty()) HybridCommandBridge.Result(
                    HybridCommandBridge.Domain.ANDROID, 2, "", "android.vulkan.probe не принимает аргументы"
                ) else runCatching {
                    HybridCommandBridge.Result(HybridCommandBridge.Domain.ANDROID, 0, nativeProbeVulkan(), "")
                }.getOrElse { error ->
                    HybridCommandBridge.Result(HybridCommandBridge.Domain.ANDROID, 1, "", error.message ?: "Vulkan probe failed")
                }
            }
            registerAndroidHandler("android.vulkan.diagnostics") { args ->
                if (args.isNotEmpty()) HybridCommandBridge.Result(
                    HybridCommandBridge.Domain.ANDROID, 2, "", "android.vulkan.diagnostics не принимает аргументы"
                ) else runCatching {
                    HybridCommandBridge.Result(HybridCommandBridge.Domain.ANDROID, 0, nativeRunVulkanDiagnostics(), "")
                }.getOrElse { error ->
                    HybridCommandBridge.Result(HybridCommandBridge.Domain.ANDROID, 1, "", error.message ?: "Vulkan diagnostics failed")
                }
            }
        }
    }
    private var installProgressCard: LinearLayout? = null
    private var progressTitleView: TextView? = null
    private var progressDetailView: TextView? = null
    private var progressPercentView: TextView? = null
    private var progressBarView: ProgressBar? = null
    private var installButtonView: TextView? = null
    private val installReceiver = object : BroadcastReceiver() {
        override fun onReceive(context: android.content.Context?, intent: Intent?) {
            if (intent?.action != RootfsInstallService.ACTION_PROGRESS) return
            val stage = intent.getStringExtra(RootfsInstallService.EXTRA_STAGE) ?: return
            val message = intent.getStringExtra(RootfsInstallService.EXTRA_MESSAGE) ?: ""
            val percent = intent.getIntExtra(RootfsInstallService.EXTRA_PERCENT, -1)
            if (stage != lastLoggedInstallStage || (percent >= 0 && percent / 10 != lastLoggedInstallPercent / 10)) {
                SweatchLog.write(this@MainActivity, "Rootfs install: stage=$stage; progress=$percent%; $message")
                lastLoggedInstallStage = stage
                lastLoggedInstallPercent = percent
            }
            renderInstallProgress(stage, message, percent)
            if (stage == "done" || stage == "error") {
                installButtonView?.isEnabled = true
                installButtonView?.alpha = 1f
                if (stage == "error") statusDialog(message)
                showScreen("linux-runtime", false)
            }
        }
    }

    private fun renderInstallProgress(stage: String, message: String, percent: Int) {
        installProgressCard?.visibility = if (stage == "idle") View.GONE else View.VISIBLE
        progressTitleView?.text = when (stage) {
            "download" -> "Загрузка образа"
            "signature" -> "Загрузка подписи"
            "verify" -> "Проверка безопасности"
            "extract" -> "Распаковка образа"
            "activate" -> "Завершение установки"
            "done" -> "Готово"
            "error" -> "Ошибка установки"
            else -> "Установка Linux"
        }
        progressDetailView?.text = message
        if (percent >= 0) {
            progressBarView?.isIndeterminate = false
            progressBarView?.progress = percent
            progressPercentView?.text = "$percent%"
        } else {
            progressBarView?.isIndeterminate = true
            progressPercentView?.text = "Выполняется…"
        }
    }

    private data class GameEntry(val name: String, val uri: Uri, val extension: String)

    /**
     * Open the SAF file once and keep its seekable descriptor alive while
     * NeXium's NativeActivity (same process) reads a /proc/<pid>/fd symlink.
     * ROM bytes are never copied into app storage.
     */
    private fun launchNexium(game: GameEntry? = null) {
        val engineLibrary = java.io.File(applicationInfo.nativeLibraryDir, "libnexium_android.so")
        if (!engineLibrary.isFile) {
            SweatchLog.write(this, "NeXium launch rejected: native engine library missing")
            statusDialog("NeXium ещё не включён в эту сборку. Сначала собери Android ARM64 engine.")
            return
        }
        if (game != null && game.extension !in listOf("nsp", "xci", "nro")) {
            SweatchLog.write(this, "NeXium launch rejected: unsupported file type .${game.extension}")
            statusDialog("Текущая версия NeXium принимает NRO, NSP и XCI. Этот файл можно только проверить в Sweatch.")
            return
        }
        var descriptor: ParcelFileDescriptor? = null
        var link: java.io.File? = null
        try {
            cleanupNexiumDocument()
            val folders = if (game == null) emptyList() else {
                descriptor = contentResolver.openFileDescriptor(game.uri, "r")
                    ?: throw IllegalStateException("SAF не выдал файловый дескриптор для ${game.name}")
                val fd = descriptor!!.fileDescriptor
                val stat = Os.fstat(fd)
                if (!OsConstants.S_ISREG(stat.st_mode)) {
                    throw IllegalArgumentException("Провайдер вернул не обычный файл; NeXium требует seekable descriptor")
                }
                Os.lseek(fd, 0L, OsConstants.SEEK_CUR)
                if (stat.st_size <= 0L) throw IllegalArgumentException("Файл пуст или его размер неизвестен")
                val root = java.io.File(getExternalFilesDir(null) ?: filesDir, "sweatch-roms")
                if (!root.exists() && !root.mkdirs()) throw IllegalStateException("Не удалось создать каталог ROM bridge")
                root.listFiles()?.forEach { stale -> runCatching { stale.delete() } }
                val safeBase = game.name.replace(Regex("[^A-Za-z0-9._-]"), "_").take(96)
                    .ifBlank { "game" }
                val safeName = "$safeBase.${game.extension}"
                link = java.io.File(root, safeName)
                if (link!!.exists() || java.nio.file.Files.isSymbolicLink(link!!.toPath())) link!!.delete()
                val procFd = "/proc/${Process.myPid()}/fd/${descriptor!!.fd}"
                Os.symlink(procFd, link!!.absolutePath)
                activeGameDescriptor = descriptor
                activeGameLink = link
                listOf(root.absolutePath)
            }
            syncNexiumSettings(folders)
            nexiumLaunchInProgress = true
            val size = if (descriptor != null) Os.fstat(descriptor!!.fileDescriptor).st_size else 0L
            SweatchLog.write(this, if (game == null) "NeXium library launched" else
                "NeXium launch: ${game.name}; SAF seekable fd attached; bytes=$size")
            startActivity(Intent(this, android.app.NativeActivity::class.java))
        } catch (error: Throwable) {
            nexiumLaunchInProgress = false
            if (activeGameDescriptor == null) runCatching { descriptor?.close() }
            runCatching { link?.delete() }
            cleanupNexiumDocument()
            syncNexiumSettings()
            SweatchLog.write(this, "NeXium launch failed", error)
            statusDialog("Не удалось открыть NeXium: ${error.message ?: "неизвестная ошибка"}")
        }
    }

    private fun cleanupNexiumDocument() {
        runCatching { activeGameDescriptor?.close() }
        activeGameDescriptor = null
        runCatching { activeGameLink?.delete() }
        activeGameLink = null
    }

    override fun onResume() {
        super.onResume()
        if (nexiumLaunchInProgress) {
            nexiumLaunchInProgress = false
            cleanupNexiumDocument()
            syncNexiumSettings()
            SweatchLog.write(this, "NeXium session returned; SAF descriptor released")
            if (currentScreen == "library") showScreen("library", false)
        }
    }

    external fun nativeInspectNro(data: ByteArray): String
    external fun nativeInspectNsp(data: ByteArray): String
    external fun nativeInspectNso(data: ByteArray): String
    external fun nativeInspectNca(header: ByteArray, fileSize: Long, prodKeys: ByteArray, titleKeys: ByteArray): String
    external fun nativeValidateKeyFile(data: ByteArray, titleFile: Boolean): String
    external fun nativeValidateKeySet(prodData: ByteArray, titleData: ByteArray): String
    external fun nativeProbeVulkan(): String
    external fun nativeRunVulkanDiagnostics(): String

    // Called by JNI for one AES-128 ECB block. XTS composition remains in the audited core.
    @Suppress("unused")
    private fun aes128EcbBlock(key: ByteArray, block: ByteArray, encrypt: Boolean): ByteArray {
        require(key.size == 16 && block.size == 16) { "AES-128 requires 16-byte key and block" }
        try {
            val cipher = Cipher.getInstance("AES/ECB/NoPadding")
            cipher.init(if (encrypt) Cipher.ENCRYPT_MODE else Cipher.DECRYPT_MODE,
                SecretKeySpec(key, "AES"))
            return cipher.doFinal(block)
        } finally {
            key.fill(0)
            block.fill(0)
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        try { System.loadLibrary("sweatch_jni") } catch (_: UnsatisfiedLinkError) {
            Toast.makeText(this, "Native core не загрузился", Toast.LENGTH_LONG).show()
        }
        selectedTheme = prefs.getString("theme", "Liquid Glass") ?: "Liquid Glass"
        syncNexiumSettings()
        configureWindow()
        SweatchLog.write(this, "MainActivity: onCreate")
        val filter = IntentFilter(RootfsInstallService.ACTION_PROGRESS)
        if (Build.VERSION.SDK_INT >= 33) registerReceiver(installReceiver, filter, RECEIVER_NOT_EXPORTED)
        else registerReceiver(installReceiver, filter)
        showScreen(if (prefs.getBoolean("onboarding_done", false)) "library" else "welcome", false)
    }

    override fun onDestroy() {
        runCatching { unregisterReceiver(installReceiver) }
        cleanupNexiumDocument()
        super.onDestroy()
    }

    private fun configureWindow() {
        window.clearFlags(WindowManager.LayoutParams.FLAG_FULLSCREEN)
        window.statusBarColor = Color.rgb(9, 15, 29)
        window.navigationBarColor = Color.rgb(9, 15, 29)
        window.decorView.systemUiVisibility = 0
        window.setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE)
    }

    private fun dp(v: Int) = (v * resources.displayMetrics.density).toInt()
    private fun color(hex: Long) = hex.toInt()

    private fun glass(fill: Int = 0x24FFFFFF, stroke: Int = 0x55FFFFFF, radius: Int = 24): GradientDrawable =
        GradientDrawable().apply {
            val themedFill = when (selectedTheme) {
                "Material" -> 0xFF202B3A.toInt()
                "Sweatch Classic" -> 0xFF202020.toInt()
                else -> fill
            }
            val themedStroke = when (selectedTheme) {
                "Material" -> 0xFF46566B.toInt()
                "Sweatch Classic" -> 0xFF454545.toInt()
                else -> stroke
            }
            setColor(themedFill)
            cornerRadius = dp(radius).toFloat()
            setStroke(dp(1), themedStroke)
        }

    private fun gradient(top: Int, bottom: Int, radius: Int = 26): GradientDrawable =
        GradientDrawable(GradientDrawable.Orientation.TL_BR, intArrayOf(top, bottom)).apply {
            cornerRadius = dp(radius).toFloat()
        }

    private fun text(value: String, size: Float, tint: Int = Color.WHITE, bold: Boolean = false): TextView =
        TextView(this).apply {
            text = value
            textSize = size
            setTextColor(tint)
            if (bold) typeface = Typeface.create("sans-serif", Typeface.BOLD)
            setLineSpacing(dp(2).toFloat(), 1f)
        }

    private fun label(value: String, size: Float = 12f): TextView =
        text(value.uppercase(), size, 0xFFA8B8CF.toInt(), true).apply { letterSpacing = 0.12f }

    private fun button(title: String, primary: Boolean = false, action: () -> Unit): TextView =
        TextView(this).apply {
            text = title
            textSize = 15f
            typeface = Typeface.create("sans-serif-medium", Typeface.NORMAL)
            gravity = Gravity.CENTER
            setTextColor(if (primary) 0xFF07111F.toInt() else Color.WHITE)
            background = if (primary) gradient(0xFFB8E8FF.toInt(), 0xFF7DBBFF.toInt(), 18)
                         else glass(0x20FFFFFF, 0x66FFFFFF, 18)
            setPadding(dp(18), dp(15), dp(18), dp(15))
            isClickable = true
            isFocusable = true
            setOnClickListener { action() }
        }

    private fun spacer(height: Int) = View(this).apply {
        layoutParams = LinearLayout.LayoutParams(1, dp(height))
    }

    private fun page(title: String, subtitle: String? = null): LinearLayout {
        val page = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(dp(22), dp(22), dp(22), dp(30))
            layoutParams = FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT)
        }
        page.addView(label("SWEATCH  /  VIRTUAL CONSOLE", 10f))
        page.addView(spacer(12))
        page.addView(text(title, 30f, Color.WHITE, true))
        if (subtitle != null) {
            page.addView(spacer(8))
            page.addView(text(subtitle, 14f, 0xFFB9C8DC.toInt()))
        }
        return page
    }

    private fun showScreen(screen: String, animate: Boolean = true) {
        currentScreen = screen
        body = FrameLayout(this)
        body.background = GradientDrawable(GradientDrawable.Orientation.TL_BR,
            intArrayOf(0xFF1A2C45.toInt(), 0xFF0D1526.toInt(), 0xFF080D18.toInt()))
        root = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setBackgroundColor(0xFF0A1020.toInt())
            addView(body, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f))
        }
        setContentView(root)
        when (screen) {
            "welcome" -> welcomeScreen()
            "setup" -> setupScreen()
            "profile" -> profileScreen()
            "settings" -> settingsScreen()
            "logs" -> logsScreen()
            "emulation-settings" -> emulationSettingsScreen()
            "gpu" -> gpuScreen()
            "gpu-diagnostics" -> gpuDiagnosticsScreen()
            "linux-runtime" -> linuxRuntimeScreen()
            else -> libraryScreen()
        }
        if (animate) {
            body.alpha = 0f
            body.translationY = dp(18).toFloat()
            body.animate().alpha(1f).translationY(0f).setDuration(280)
                .setInterpolator(DecelerateInterpolator()).start()
        }
    }

    private fun mount(view: View) {
        body.removeAllViews()
        body.addView(view, FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT))
    }

    private fun welcomeScreen() {
        val p = page("Твоя игровая\nбиблиотека.", "Sweatch — единое пространство для твоих игр, настроек и будущей эмуляции Nintendo Switch.")
        p.addView(spacer(34))
        val hero = FrameLayout(this).apply {
            background = gradient(0x665D9DDB, 0x223A5D91, 34)
            layoutParams = LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, dp(230))
        }
        val glow = TextView(this).apply {
            text = "S"
            textSize = 150f
            typeface = Typeface.create("sans-serif-black", Typeface.BOLD)
            setTextColor(0x55D4F1FF)
            gravity = Gravity.CENTER
        }
        hero.addView(glow, FrameLayout.LayoutParams(-1, -1))
        val caption = text("PLAY  •  DISCOVER  •  ENJOY", 11f, 0xFFE2F4FF.toInt(), true).apply {
            gravity = Gravity.CENTER
            letterSpacing = 0.18f
        }
        hero.addView(caption, FrameLayout.LayoutParams(-1, dp(48), Gravity.BOTTOM))
        p.addView(hero)
        p.addView(spacer(26))
        p.addView(text("Начнём с небольшой настройки", 19f, Color.WHITE, true))
        p.addView(spacer(8))
        p.addView(text("Укажи папку с играми, добавь собственные ключи и настрой свой профиль. Это займёт всего пару минут.", 14f, 0xFFB9C8DC.toInt()))
        p.addView(View(this), LinearLayout.LayoutParams(1, 0, 1f))
        p.addView(button("Начать настройку  →", true) { showScreen("setup") })
        mount(p)
    }

    private fun setupScreen() {
        val scroll = ScrollView(this).apply {
            isFillViewport = true
            isVerticalScrollBarEnabled = true
            overScrollMode = View.OVER_SCROLL_IF_CONTENT_SCROLLS
        }
        val p = page("Подключим\nтвою библиотеку", "Выбери папку с файлами игр и добавь ключи, которыми имеешь право пользоваться.")
        p.addView(spacer(20))
        p.addView(label("01  /  ПАПКА С ИГРАМИ"))
        p.addView(spacer(8))
        p.addView(selectionCard("Папка библиотеки", prefs.getString("games_folder_name", "Не выбрана") ?: "Не выбрана",
            "Выбрать папку  ↗") { chooseFolder() })
        p.addView(spacer(18))
        p.addView(label("02  /  PRODUCT KEYS"))
        p.addView(spacer(8))
        p.addView(selectionCard("prod.keys", (prefs.getString("prod_keys_name", "Не выбран") ?: "Не выбран") + "\n" + (prefs.getString("prod_keys_status", "Не проверен") ?: "Не проверен"),
            "Выбрать файл  ↗") { chooseKeyFile(44) })
        p.addView(spacer(14))
        p.addView(label("03  /  TITLE KEYS"))
        p.addView(spacer(8))
        p.addView(selectionCard("title.keys", (prefs.getString("title_keys_name", "Не выбран") ?: "Не выбран") + "\n" + (prefs.getString("title_keys_status", "Не проверен") ?: "Не проверен"),
            "Выбрать файл  ↗") { chooseKeyFile(45) })
        p.addView(spacer(14))
        val keyStoreStatus = prefs.getString("key_store_status", null)
        if (keyStoreStatus != null) {
            p.addView(selectionCard("Проверка набора ключей", keyStoreStatus, "Повторить проверку  ↻") {
                try {
                    val result = validateSelectedKeySet() ?: "Выбери оба файла ключей"
                    prefs.edit().putString("key_store_status", result).apply()
                    showScreen("setup", false)
                } catch (e: Exception) {
                    Toast.makeText(this, "Не удалось проверить набор: ${e.message}", Toast.LENGTH_LONG).show()
                }
            })
            p.addView(spacer(14))
        }
        p.addView(text("Файлы остаются на устройстве. При выборе обоих файлов Sweatch объединяет записи только на время проверки в памяти. NCA пока не расшифровывается.", 12f, 0xFF9EADC2.toInt()))
        p.addView(spacer(24))
        p.addView(button("Далее  →", true) { showScreen("profile") })
        p.addView(spacer(10))
        p.addView(button("Назад") { showScreen("welcome") })
        scroll.addView(p)
        mount(scroll)
    }

    private fun selectionCard(title: String, value: String, actionTitle: String, action: () -> Unit): View {
        val box = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(dp(16), dp(15), dp(16), dp(15))
            background = glass(0x25FFFFFF, 0x55FFFFFF, 22)
        }
        box.addView(text(title, 16f, Color.WHITE, true))
        box.addView(spacer(4))
        box.addView(text(value, 12f, 0xFFB9C8DC.toInt()))
        box.addView(spacer(12))
        box.addView(button(actionTitle, false, action))
        return box
    }

    private fun profileScreen() {
        val scroll = ScrollView(this).apply {
            isFillViewport = true
            isVerticalScrollBarEnabled = true
            overScrollMode = View.OVER_SCROLL_IF_CONTENT_SCROLLS
        }
        val p = page("Настроим\nпод тебя", "Выбери имя профиля и внешний вид Sweatch. Эти параметры можно поменять позже.")
        p.addView(spacer(24))
        p.addView(label("ИМЯ ПРОФИЛЯ"))
        val name = EditText(this).apply {
            setSingleLine(true)
            textSize = 16f
            setTextColor(Color.WHITE)
            setHintTextColor(0xFF8495AC.toInt())
            hint = "Например, Player One"
            setText(prefs.getString("player_name", "") ?: "")
            setPadding(dp(16), dp(14), dp(16), dp(14))
            background = glass(0x25FFFFFF, 0x66FFFFFF, 18)
        }
        p.addView(spacer(8))
        p.addView(name, LinearLayout.LayoutParams(-1, dp(54)))
        p.addView(spacer(24))
        p.addView(label("ТЕМА ОФОРМЛЕНИЯ"))
        p.addView(spacer(10))
        val themes = listOf("Liquid Glass", "Material", "Sweatch Classic")
        themes.forEach { theme ->
            val selected = theme == selectedTheme
            val tile = TextView(this).apply {
                text = (if (selected) "●  " else "○  ") + theme +
                    if (theme == "Liquid Glass") "   ·   Стекло и глубина" else if (theme == "Material") "   ·   Чистые поверхности" else "   ·   Классический вид"
                textSize = 14f
                setTextColor(Color.WHITE)
                setPadding(dp(16), dp(17), dp(16), dp(17))
                background = if (selected) glass(0x557CCBFF, 0xFF9BD9FF.toInt(), 18) else glass(0x20FFFFFF, 0x44FFFFFF, 18)
                setOnClickListener {
                    prefs.edit().putString("player_name", name.text.toString()).apply()
                    selectedTheme = theme
                    showScreen("profile", false)
                }
            }
            p.addView(tile, LinearLayout.LayoutParams(-1, ViewGroup.LayoutParams.WRAP_CONTENT).apply { bottomMargin = dp(10) })
        }
        p.addView(spacer(18))
        p.addView(button("Сохранить и открыть библиотеку  →", true) {
            prefs.edit().putString("player_name", name.text.toString().trim())
                .putString("theme", selectedTheme).putBoolean("onboarding_done", true).apply()
            showScreen("library")
        })
        p.addView(spacer(10))
        p.addView(button("Назад") { showScreen("setup") })
        scroll.addView(p)
        mount(scroll)
    }

    private fun libraryScreen() {
        if (games.isEmpty()) scanGames()
        val scroll = ScrollView(this).apply {
            isFillViewport = true
            isVerticalScrollBarEnabled = true
            overScrollMode = View.OVER_SCROLL_IF_CONTENT_SCROLLS
        }
        val p = page("Мои игры", "Твоя коллекция в одном месте.")
        val header = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
        }
        val hello = text("Привет, ${prefs.getString("player_name", "Player")?.ifBlank { "Player" } ?: "Player"}", 14f, 0xFFB9C8DC.toInt(), true)
        header.addView(hello, LinearLayout.LayoutParams(0, -2, 1f))
        header.addView(button("⚙", false) { showScreen("settings") })
        p.addView(spacer(16))
        p.addView(header)
        p.addView(spacer(14))
        p.addView(button("Диагностика GPU / Vulkan  ↗", false) { showScreen("gpu") })
        p.addView(spacer(10))
        p.addView(button("Linux Runtime / Bridge  ↗", false) { showScreen("linux-runtime") })
        p.addView(spacer(10))
        p.addView(button("NeXium — Switch Engine (эксперимент)  ↗", true) { launchNexium() })
        p.addView(spacer(20))
        val folder = prefs.getString("games_folder_uri", null)
        if (folder == null) {
            p.addView(emptyLibrary())
        } else {
            p.addView(button("Обновить библиотеку  ↻", false) { scanGames(); showScreen("library", false) })
            p.addView(spacer(14))
            if (games.isEmpty()) {
                p.addView(emptyLibrary())
            } else {
                val grid = GridLayout(this).apply {
                    columnCount = 2
                    useDefaultMargins = false
                }
                games.forEachIndexed { index, game ->
                    val card = gameCard(game, index)
                    val lp = GridLayout.LayoutParams().apply {
                        width = 0
                        columnSpec = GridLayout.spec(index % 2, 1f)
                        setMargins(dp(5), dp(5), dp(5), dp(9))
                    }
                    grid.addView(card, lp)
                }
                p.addView(grid)
            }
        }
        p.addView(spacer(24))
        p.addView(label("СТАТУС ПРОЕКТА"))
        p.addView(spacer(8))
        p.addView(text("Sweatch пока умеет находить и проверять структуру NRO / NSP / NSO. Запуск игр и NCA-дешифрование ещё разрабатываются.", 12f, 0xFFFFD6A0.toInt()))
        scroll.addView(p)
        mount(scroll)
    }

    private fun settingsScreen() {
        val scroll = ScrollView(this).apply {
            isFillViewport = true
            isVerticalScrollBarEnabled = true
            overScrollMode = View.OVER_SCROLL_IF_CONTENT_SCROLLS
        }
        val p = page("Настройки", "Параметры Sweatch и инструменты диагностики.")
        p.addView(spacer(22))
        p.addView(selectionCard("Библиотека и профиль", "Папка игр, ключи и оформление приложения.", "Открыть настройки  →") {
            showScreen("setup")
        })
        p.addView(spacer(14))
        p.addView(selectionCard("Эмуляция Nintendo Switch", "Параметры движка NeXium. Настройки сохраняются в общей конфигурации Sweatch и применяются при следующем запуске движка.", "Настроить эмуляцию  →") {
            showScreen("emulation-settings")
        })
        p.addView(spacer(14))
        p.addView(selectionCard("Журнал приложения", "События запуска, установка Linux, ошибки и диагностическая информация.", "Открыть журнал  →") {
            showScreen("logs")
        })
        p.addView(spacer(14))
        p.addView(button("Назад к библиотеке", false) { showScreen("library") })
        scroll.addView(p)
        mount(scroll)
    }


    private fun nexiumBool(key: String, default: Boolean = true): Boolean =
        prefs.getBoolean("nexium_$key", default)

    private fun setNexiumBool(key: String, value: Boolean) {
        prefs.edit().putBoolean("nexium_$key", value).apply()
        syncNexiumSettings()
    }

    // NeXium's AndroidActivity reads config/android-settings.json from
    // AndroidApp.external_data_path() (or internal_data_path() as fallback).
    // Keep the configuration owned by Sweatch and export it before engine startup.
    private fun syncNexiumSettings(romFolders: List<String> = emptyList()) {
        runCatching {
            val rootDir = getExternalFilesDir(null) ?: filesDir
            val configDir = java.io.File(rootDir, "config")
            if (!configDir.exists() && !configDir.mkdirs()) {
                throw IllegalStateException("Не удалось создать каталог конфигурации NeXium")
            }
            val json = org.json.JSONObject().apply {
                put("rom_folders", org.json.JSONArray(romFolders))
                put("touch_overlay", nexiumBool("touch_overlay", true))
                put("docked", nexiumBool("docked", false))
                put("audio_volume", prefs.getFloat("nexium_audio_volume", 1.0f).coerceIn(0f, 1f).toDouble())
                put("multicore", nexiumBool("multicore", true))
                put("show_hud", nexiumBool("show_hud", true))
                put("async_shaders", nexiumBool("async_shaders", true))
                put("async_render", nexiumBool("async_render", true))
                put("fastmem", nexiumBool("fastmem", true))
                put("nce", nexiumBool("nce", true))
            }
            java.io.File(configDir, "android-settings.json").writeText(json.toString(2))
            SweatchLog.write(this, "NeXium settings synchronized; rom_folders=${romFolders.size}")
        }.onFailure {
            SweatchLog.write(this, "NeXium settings sync failed: ${it.message}")
        }
    }

    private fun emulationSettingsScreen() {
        val scroll = ScrollView(this).apply {
            isFillViewport = true
            isVerticalScrollBarEnabled = true
            overScrollMode = View.OVER_SCROLL_IF_CONTENT_SCROLLS
        }
        val p = page("Эмуляция", "Параметры NeXium управляются из Sweatch. Изменения применяются при следующем старте движка.")
        p.addView(spacer(18))
        p.addView(label("ПРОИЗВОДИТЕЛЬНОСТЬ"))
        p.addView(spacer(8))
        p.addView(nexiumToggleCard("NCE CPU backend", "Нативный execution backend. Требует Fastmem; при отключении используется Dynarmic.", "nce", true))
        p.addView(spacer(10))
        p.addView(nexiumToggleCard("Fastmem", "Ускоренный доступ к памяти гостевой системы.", "fastmem", true))
        p.addView(spacer(10))
        p.addView(nexiumToggleCard("Multicore", "Многопоточная эмуляция CPU.", "multicore", true))
        p.addView(spacer(10))
        p.addView(nexiumToggleCard("Асинхронные шейдеры", "Компиляция шейдеров в фоне; возможны временные подтормаживания при первом показе эффектов.", "async_shaders", true))
        p.addView(spacer(10))
        p.addView(nexiumToggleCard("Асинхронный рендеринг", "Разрешить асинхронную обработку графических задач.", "async_render", true))
        p.addView(spacer(18))
        p.addView(label("УПРАВЛЕНИЕ И ИЗОБРАЖЕНИЕ"))
        p.addView(spacer(8))
        p.addView(nexiumToggleCard("Экранные кнопки", "Показывать сенсорный геймпад поверх игры.", "touch_overlay", true))
        p.addView(spacer(10))
        p.addView(nexiumToggleCard("HUD производительности", "Показывать FPS и время композиции кадра.", "show_hud", true))
        p.addView(spacer(10))
        p.addView(nexiumToggleCard("Режим Docked", "Эмулировать подключённую док-станцию вместо Handheld.", "docked", false))
        p.addView(spacer(18))
        p.addView(text("Эти параметры уже передаются в конфигурацию нативного Android-движка. Сейчас они применяются при старте NeXium; переключение активной сессии без перезапуска добавим через Engine Session API.", 12f, 0xFFB9C8DC.toInt()))
        p.addView(spacer(18))
        p.addView(button("Назад к настройкам", false) { showScreen("settings") })
        scroll.addView(p)
        mount(scroll)
    }

    private fun nexiumToggleCard(title: String, description: String, key: String, default: Boolean): View {
        val enabled = nexiumBool(key, default)
        val box = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(dp(16), dp(14), dp(16), dp(14))
            background = glass(0x25FFFFFF, 0x55FFFFFF, 20)
        }
        box.addView(text(title, 15f, Color.WHITE, true))
        box.addView(spacer(5))
        box.addView(text(description, 12f, 0xFFB9C8DC.toInt()))
        box.addView(spacer(10))
        box.addView(button(if (enabled) "Включено  ✓" else "Выключено", enabled) {
            setNexiumBool(key, !nexiumBool(key, default))
            showScreen("emulation-settings", false)
        })
        return box
    }

    private fun logsScreen() {
        val scroll = ScrollView(this).apply {
            isFillViewport = true
            isVerticalScrollBarEnabled = true
            overScrollMode = View.OVER_SCROLL_IF_CONTENT_SCROLLS
        }
        val p = page("Журнал", "События сохраняются на устройстве между запусками. Если приложение закроется во время установки, открой этот экран после повторного запуска.")
        p.addView(spacer(16))
        val logView = text(SweatchLog.read(this), 11f, 0xFFD4E0EF.toInt()).apply {
            typeface = Typeface.MONOSPACE
            setTextIsSelectable(true)
            setPadding(dp(12), dp(12), dp(12), dp(12))
            background = glass(0x33101828, 0x446F89A8, 14)
        }
        p.addView(text("Полный локальный журнал · события Android, Linux bridge, SAF, установки и NeXium. Хранится на устройстве.", 11f, 0xFF9EADC2.toInt()))
        p.addView(spacer(8))
        p.addView(logView, LinearLayout.LayoutParams(-1, ViewGroup.LayoutParams.WRAP_CONTENT))
        p.addView(spacer(14))
        p.addView(button("⧉  Скопировать журнал", true) {
            val clipboard = getSystemService(CLIPBOARD_SERVICE) as ClipboardManager
            clipboard.setPrimaryClip(ClipData.newPlainText("Sweatch diagnostic log", SweatchLog.read(this)))
            Toast.makeText(this, "Журнал скопирован", Toast.LENGTH_SHORT).show()
        })
        p.addView(spacer(9))
        p.addView(button("↻  Обновить", false) { showScreen("logs", false) })
        p.addView(spacer(9))
        p.addView(button("Поделиться полным журналом", false) {
            val send = Intent(Intent.ACTION_SEND).apply {
                type = "text/plain"
                putExtra(Intent.EXTRA_SUBJECT, "Sweatch — полный журнал событий")
                putExtra(Intent.EXTRA_TEXT, SweatchLog.read(this@MainActivity))
            }
            startActivity(Intent.createChooser(send, "Передать журнал Sweatch"))
        })
        p.addView(spacer(9))
        p.addView(button("Очистить журнал", false) {
            SweatchLog.clear(this)
            showScreen("logs", false)
        })
        p.addView(spacer(18))
        p.addView(button("Назад к настройкам", false) { showScreen("settings") })
        scroll.addView(p)
        mount(scroll)
    }
    private fun linuxRuntimeScreen() {
        val scroll = ScrollView(this).apply {
            isFillViewport = true
            isVerticalScrollBarEnabled = true
            overScrollMode = View.OVER_SCROLL_IF_CONTENT_SCROLLS
        }
        val p = page("Linux Runtime", "Гибридная среда Android + Linux ARM64. Android остаётся владельцем GPU, аудио, ввода и жизненного цикла.")
        val report = linuxRuntime.inspect()
        p.addView(spacer(18))
        p.addView(selectionCard("Состояние Linux Runtime", report.details, "Обновить статус  ↻") {
            showScreen("linux-runtime", false)
        })
        p.addView(spacer(14))
        p.addView(text("Статус: ${if (report.canLaunch) "готов к smoke test" else "пока не готов"}", 14f,
            if (report.canLaunch) 0xFF9CE6B0.toInt() else 0xFFFFD6A0.toInt(), true))
        p.addView(spacer(12))

        val installCard = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(dp(16), dp(15), dp(16), dp(15))
            background = glass(0x25FFFFFF, 0x55FFFFFF, 22)
            visibility = View.GONE
        }
        installProgressCard = installCard
        val progressTitle = text("Подготовка загрузки…", 14f, Color.WHITE, true).also { progressTitleView = it }
        val progressDetail = text("Ожидание подключения", 12f, 0xFFB9C8DC.toInt()).also { progressDetailView = it }
        val progressPercent = text("—", 13f, 0xFFBDEAFF.toInt(), true).also { progressPercentView = it }
        val progressBar = ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal).apply {
            max = 100
            progress = 0
            isIndeterminate = true
        }.also { progressBarView = it }
        installCard.addView(progressTitle)
        installCard.addView(spacer(7))
        installCard.addView(progressDetail)
        installCard.addView(spacer(10))
        installCard.addView(progressBar, LinearLayout.LayoutParams(-1, dp(8)))
        installCard.addView(spacer(5))
        installCard.addView(progressPercent)
        p.addView(installCard)
        p.addView(spacer(12))

        val installButton = button("Установить Linux ARM64  ↓", true) {
            val serviceIntent = Intent(this, RootfsInstallService::class.java).setAction(RootfsInstallService.ACTION_START)
            if (Build.VERSION.SDK_INT >= 26) startForegroundService(serviceIntent) else startService(serviceIntent)
            installButtonView?.isEnabled = false
            installButtonView?.alpha = 0.55f
            renderInstallProgress("download", "Загрузка продолжится в фоне. Смотри уведомление Sweatch.", 0)
        }.also { installButtonView = it }
        p.addView(installButton)
        if (RootfsInstallService.isRunning(this)) {
            installButton.isEnabled = false
            installButton.alpha = 0.55f
            installCard.visibility = View.VISIBLE
            val saved = getSharedPreferences("rootfs_install", MODE_PRIVATE)
            renderInstallProgress(saved.getString("stage", "download") ?: "download",
                saved.getString("message", "Установка продолжается…") ?: "Установка продолжается…",
                saved.getInt("percent", -1))
        }

        p.addView(spacer(12))
        p.addView(button("Проверить гибридный мост Android ↔ Linux  ⇄", true) {
            Toast.makeText(this, "Проверка маршрутизации команд…", Toast.LENGTH_SHORT).show()
            Thread {
                val androidResult = hybridBridge.execute(HybridCommandBridge.Request("android.device.info"))
                val androidGpu = hybridBridge.execute(HybridCommandBridge.Request("android.vulkan.probe"))
                val linuxResult = runCatching {
                    hybridBridge.execute(HybridCommandBridge.Request("linux.uname", listOf("-m"), timeoutSeconds = 12))
                }.getOrElse { error ->
                    HybridCommandBridge.Result(HybridCommandBridge.Domain.LINUX, 1, "", error.message ?: "Linux bridge error")
                }
                val exchangeResult = runCatching {
                    hybridBridge.execute(HybridCommandBridge.Request(
                        "linux.ls", listOf("-ld", "/sweatch", "/sweatch/input", "/sweatch/output"), timeoutSeconds = 12
                    ))
                }.getOrElse { error ->
                    HybridCommandBridge.Result(HybridCommandBridge.Domain.LINUX, 1, "", error.message ?: "Linux exchange mount error")
                }
                val report = buildString {
                    append("ANDROID ROUTE · ")
                    append(if (androidResult.succeeded) "OK" else "ERROR")
                    append("\n")
                    append(androidResult.stdout)
                    if (androidResult.stderr.isNotBlank()) append(androidResult.stderr).append("\n")
                    append("\nANDROID VULKAN ROUTE · ")
                    append(if (androidGpu.succeeded) "OK" else "ERROR")
                    append("\n").append(androidGpu.stdout)
                    if (androidGpu.stderr.isNotBlank()) append(androidGpu.stderr)
                    append("\nLINUX ROUTE · ")
                    append(if (linuxResult.succeeded && linuxResult.stdout.trim() == "aarch64") "OK" else "ERROR")
                    append("\nexit=").append(linuxResult.exitCode)
                    append("\nstdout:\n").append(linuxResult.stdout)
                    append("\nstderr:\n").append(linuxResult.stderr)
                    append("\nSHARED FILE EXCHANGE · ")
                    append(if (exchangeResult.succeeded) "OK" else "ERROR")
                    append("\nexit=").append(exchangeResult.exitCode)
                    append("\n").append(exchangeResult.stdout)
                    if (exchangeResult.stderr.isNotBlank()) append(exchangeResult.stderr)
                }
                runOnUiThread { statusDialog(report) }
            }.start()
        })
        p.addView(spacer(12))
        p.addView(button("Запустить Linux smoke test  →", true) {
            if (!report.canLaunch) {
                statusDialog("Сначала установи PRoot и Linux ARM64 rootfs. Установка rootfs уже доступна выше.")
            } else {
                Toast.makeText(this, "Запуск Linux smoke test…", Toast.LENGTH_SHORT).show()
                Thread {
                    val message = try {
                        val result = linuxRuntime.runSmokeTest()
                        "Exit code: ${result.exitCode}\nSTDOUT:\n${result.stdout}\nSTDERR:\n${result.stderr}"
                    } catch (e: Exception) {
                        "Linux smoke test не выполнен: ${e.message ?: e.javaClass.simpleName}"
                    }
                    runOnUiThread { statusDialog(message) }
                }.start()
            }
        })
        p.addView(spacer(14))
        p.addView(text("Sweatch сначала пробует GeoIP-зеркало Arch Linux ARM, затем последовательно переключается на официальные региональные зеркала. Во время загрузки показывается процент, если сервер сообщает размер файла; на этапах проверки подписи и распаковки отображается индикатор процесса. Архив обязательно проверяется PGP-подписью до распаковки.", 12f, 0xFFB9C8DC.toInt()))
        p.addView(spacer(20))
        p.addView(button("Назад к библиотеке", false) { showScreen("library") })
        scroll.addView(p)
        mount(scroll)
    }

    private fun gpuScreen() {
        val scroll = ScrollView(this).apply {
            isFillViewport = true
            isVerticalScrollBarEnabled = true
            overScrollMode = View.OVER_SCROLL_IF_CONTENT_SCROLLS
        }
        val p = page("GPU / Vulkan", "Сведения о Vulkan, которые сообщает системный Android-драйвер. Проверка не меняет системные драйверы и не требует root.")
        p.addView(spacer(18))
        val report = try {
            nativeProbeVulkan()
        } catch (e: UnsatisfiedLinkError) {
            "Native Vulkan probe недоступен: ${e.message ?: "JNI symbol missing"}"
        } catch (e: Exception) {
            "Не удалось выполнить Vulkan probe: ${e.message ?: e.javaClass.simpleName}"
        }
        p.addView(selectionCard("Результат проверки", report, "Повторить проверку  ↻") {
            showScreen("gpu", false)
        })
        p.addView(spacer(14))
        p.addView(text("Важно: наличие Vulkan API само по себе не доказывает аппаратный рендеринг. Sweatch отдельно показывает тип физического устройства; CPU device помечается как software. KGSL/Turnip пока не включаются и не подменяют системный драйвер.", 12f, 0xFFB9C8DC.toInt()))
        p.addView(spacer(14))
        p.addView(button("Расширенная диагностика и тест GPU  →", true) {
            showScreen("gpu-diagnostics")
        })
        p.addView(spacer(18))
        p.addView(button("Назад к библиотеке", false) { showScreen("library") })
        scroll.addView(p)
        mount(scroll)
    }

    private fun gpuDiagnosticsScreen() {
        val scroll = ScrollView(this).apply {
            isFillViewport = true
            isVerticalScrollBarEnabled = true
            overScrollMode = View.OVER_SCROLL_IF_CONTENT_SCROLLS
        }
        val p = page("Расширенная диагностика", "Проверка лимитов устройства, доступных memory heaps, формата RGBA8 и базовой операции GPU transfer.")
        p.addView(spacer(18))
        val report = try {
            nativeRunVulkanDiagnostics()
        } catch (e: UnsatisfiedLinkError) {
            "Vulkan diagnostics недоступна: ${e.message ?: "JNI symbol missing"}"
        } catch (e: Exception) {
            "Ошибка диагностики: ${e.message ?: e.javaClass.simpleName}"
        }
        p.addView(selectionCard("Отчёт диагностики", report, "Запустить повторно  ↻") {
            showScreen("gpu-diagnostics", false)
        })
        p.addView(spacer(14))
        p.addView(text("Тест fill измеряет время отправки команды и ожидания fence для 8 MiB host-visible буфера. Это не пропускная способность выделенной видеопамяти и не тест вычислительных шейдеров. Результат зависит от системного драйвера и нагрузки устройства.", 12f, 0xFFB9C8DC.toInt()))
        p.addView(spacer(18))
        p.addView(button("Назад к Vulkan", false) { showScreen("gpu") })
        scroll.addView(p)
        mount(scroll)
    }

    private fun emptyLibrary(): View {
        val box = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            gravity = Gravity.CENTER
            setPadding(dp(22), dp(30), dp(22), dp(30))
            background = glass(0x25FFFFFF, 0x55FFFFFF, 26)
        }
        box.addView(text("✦", 42f, 0xFFBDEAFF.toInt(), true).apply { gravity = Gravity.CENTER })
        box.addView(spacer(10))
        box.addView(text("Здесь появятся твои игры", 18f, Color.WHITE, true).apply { gravity = Gravity.CENTER })
        box.addView(spacer(8))
        box.addView(text("Добавь папку с NSP, NRO или NSO — Sweatch соберёт из них аккуратную сетку.", 13f, 0xFFB9C8DC.toInt()).apply { gravity = Gravity.CENTER })
        box.addView(spacer(18))
        box.addView(button("Выбрать папку с играми", true) { showScreen("setup") })
        return box
    }

    private fun gameCard(game: GameEntry, index: Int): View {
        val palettes = arrayOf(
            intArrayOf(0xFF315B82.toInt(), 0xFF182A49.toInt()),
            intArrayOf(0xFF65517F.toInt(), 0xFF29213F.toInt()),
            intArrayOf(0xFF36766E.toInt(), 0xFF193D43.toInt()),
            intArrayOf(0xFF87603E.toInt(), 0xFF3D2B27.toInt())
        )
        val palette = palettes[index % palettes.size]
        val card = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            background = glass(0x27FFFFFF, 0x66FFFFFF, 22)
            clipToOutline = true
            setPadding(dp(8), dp(8), dp(8), dp(12))
            isClickable = true
            isFocusable = true
            setOnClickListener { gameActions(game) }
        }
        val art = FrameLayout(this).apply {
            background = gradient(palette[0], palette[1], 17)
            layoutParams = LinearLayout.LayoutParams(-1, dp(150))
        }
        art.addView(text(game.extension.uppercase(), 34f, 0xCCFFFFFF.toInt(), true).apply {
            gravity = Gravity.CENTER
        }, FrameLayout.LayoutParams(-1, -1))
        card.addView(art)
        card.addView(spacer(10))
        card.addView(text(game.name, 14f, Color.WHITE, true).apply { maxLines = 2; ellipsize = android.text.TextUtils.TruncateAt.END })
        card.addView(spacer(4))
        card.addView(text(game.extension.uppercase() + "  •  ОТКРЫТЬ", 10f, 0xFFB9C8DC.toInt(), true))
        return card
    }

    private fun gameActions(game: GameEntry) {
        val dialog = android.app.Dialog(this)
        val box = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(dp(22), dp(22), dp(22), dp(22))
            background = GradientDrawable().apply {
                setColor(0xFF17263B.toInt())
                cornerRadius = dp(24).toFloat()
                setStroke(dp(1), 0x66FFFFFF)
            }
        }
        SweatchLog.write(this, "Game selected from library: ${game.name}")
        box.addView(text(game.name, 19f, Color.WHITE, true))
        box.addView(spacer(8))
        box.addView(text("${game.extension.uppercase()} · NeXium получит seekable файловый дескриптор SAF без копирования ROM.", 12f, 0xFFB9C8DC.toInt()))
        box.addView(spacer(16))
        box.addView(button("Запустить в NeXium  ▶", true) {
            dialog.dismiss()
            launchNexium(game)
        })
        box.addView(spacer(8))
        box.addView(button("Проверить структуру файла", false) {
            dialog.dismiss()
            inspectGame(game)
        })
        box.addView(spacer(8))
        box.addView(button("Закрыть", false) { dialog.dismiss() })
        dialog.setContentView(box)
        dialog.show()
        dialog.window?.setBackgroundDrawableResource(android.R.color.transparent)
        dialog.window?.setLayout((resources.displayMetrics.widthPixels * 0.90f).toInt(), -2)
    }

    private fun chooseFolder() {
        val intent = Intent(Intent.ACTION_OPEN_DOCUMENT_TREE).apply {
            addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION or Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION)
        }
        SweatchLog.write(this, "SAF folder picker opened")
        startActivityForResult(intent, 46)
    }

    private fun chooseKeyFile(code: Int) {
        val intent = Intent(Intent.ACTION_OPEN_DOCUMENT).apply {
            addCategory(Intent.CATEGORY_OPENABLE)
            type = "*/*"
            addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION or Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION)
        }
        SweatchLog.write(this, "SAF key picker opened; request=$code")
        startActivityForResult(intent, code)
    }

    private fun readKeyFile(uri: Uri): ByteArray {
        val buffer = ByteArray(1024 * 1024 + 1)
        var total = 0
        try {
            val input = if (uri.scheme == "file") {
                java.io.FileInputStream(java.io.File(uri.path
                    ?: throw IllegalArgumentException("Путь к локальному файлу ключей отсутствует")))
            } else {
                contentResolver.openInputStream(uri)
            }
            input?.use {
                while (total < buffer.size) {
                    val count = it.read(buffer, total, buffer.size - total)
                    if (count < 0) break
                    if (count == 0) continue
                    total += count
                }
            } ?: throw IllegalStateException("Не удалось открыть файл ключей")
            if (total > 1024 * 1024) throw IllegalArgumentException("Файл ключей превышает лимит 1 MiB")
            if (total == 0) throw IllegalArgumentException("Файл ключей пуст")
            return buffer.copyOf(total)
        } finally {
            buffer.fill(0)
        }
    }

    // SAF providers are not required to support persistable grants for every URI.
    // Key files are copied into app-private storage after validation; game folders
    // retain a transient grant when persistence is unsupported.
    private fun saveKeyFilePrivately(source: Uri, targetName: String): Uri {
        val bytes = readKeyFile(source)
        return try {
            val directory = java.io.File(filesDir, "keys").apply { mkdirs() }
            val target = java.io.File(directory, targetName)
            java.io.FileOutputStream(target).use { it.write(bytes) }
            Uri.fromFile(target)
        } finally {
            bytes.fill(0)
        }
    }

    private fun persistTreeGrant(uri: Uri, result: Intent): Boolean {
        val persistable = result.flags and Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION != 0
        val access = result.flags and (Intent.FLAG_GRANT_READ_URI_PERMISSION or Intent.FLAG_GRANT_WRITE_URI_PERMISSION)
        if (!persistable || access == 0) return false
        return runCatching {
            contentResolver.takePersistableUriPermission(uri, access)
            true
        }.getOrDefault(false)
    }

    private fun validateSelectedKeySet(): String? {
        val prodUri = prefs.getString("prod_keys_uri", null)?.let(Uri::parse) ?: return null
        val titleUri = prefs.getString("title_keys_uri", null)?.let(Uri::parse) ?: return null
        val prod = readKeyFile(prodUri)
        return try {
            val title = readKeyFile(titleUri)
            try {
                nativeValidateKeySet(prod, title)
            } finally {
                title.fill(0)
            }
        } finally {
            prod.fill(0)
        }
    }

    private fun validateKeyFile(uri: Uri, titleFile: Boolean): String {
        val bytes = readKeyFile(uri)
        return try {
            nativeValidateKeyFile(bytes, titleFile)
        } finally {
            bytes.fill(0)
        }
    }

    private fun displayName(uri: Uri): String {
        contentResolver.query(uri, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)?.use { cursor ->
            if (cursor.moveToFirst()) {
                val idx = cursor.getColumnIndex(OpenableColumns.DISPLAY_NAME)
                if (idx >= 0) return cursor.getString(idx) ?: "Файл"
            }
        }
        return uri.lastPathSegment ?: "Файл"
    }

    @Deprecated("Legacy result API retained for compatibility")
    override fun onActivityResult(requestCode: Int, resultCode: Int, data: Intent?) {
        super.onActivityResult(requestCode, resultCode, data)
        if (resultCode != RESULT_OK || data?.data == null) return
        val uri = data.data!!
        try {
            when (requestCode) {
                44 -> {
                    val name = displayName(uri)
                    val report = validateKeyFile(uri, false)
                    val editor = prefs.edit().putString("prod_keys_name", name)
                        .putString("prod_keys_status", report)
                    if (report.startsWith("Формат файла корректен.")) {
                        val privateUri = saveKeyFilePrivately(uri, "prod.keys")
                        editor.putString("prod_keys_uri", privateUri.toString())
                    } else {
                        editor.remove("prod_keys_uri")
                    }
                    editor.apply()
                    SweatchLog.write(this, "prod.keys validation: $report")
                    val merged = validateSelectedKeySet()
                    if (merged != null) prefs.edit().putString("key_store_status", merged).apply()
                }
                45 -> {
                    val name = displayName(uri)
                    val report = validateKeyFile(uri, true)
                    val editor = prefs.edit().putString("title_keys_name", name)
                        .putString("title_keys_status", report)
                    if (report.startsWith("Формат файла корректен.")) {
                        val privateUri = saveKeyFilePrivately(uri, "title.keys")
                        editor.putString("title_keys_uri", privateUri.toString())
                    } else {
                        editor.remove("title_keys_uri")
                    }
                    editor.apply()
                    SweatchLog.write(this, "title.keys validation: $report")
                    val merged = validateSelectedKeySet()
                    if (merged != null) prefs.edit().putString("key_store_status", merged).apply()
                }
                46 -> {
                    val persisted = persistTreeGrant(uri, data)
                    SweatchLog.write(this, "SAF game folder selected; persistable=$persisted")
                    prefs.edit()
                        .putString("games_folder_uri", uri.toString())
                        .putString("games_folder_name", displayName(uri))
                        .putBoolean("games_folder_persisted", persisted)
                        .putString("games_folder_access_status",
                            if (persisted) "Доступ к папке сохранён"
                            else "Провайдер не поддержал постоянный доступ. Папка доступна до закрытия приложения; после перезапуска выбери её снова.")
                        .apply()
                    scanGames()
                    if (!persisted) Toast.makeText(this,
                        "Постоянный доступ не поддерживается выбранным файловым провайдером. Попробуй выбрать папку через системное приложение «Файлы».",
                        Toast.LENGTH_LONG).show()
                }
            }
            if (currentScreen == "setup") showScreen("setup", false)
            else if (currentScreen == "library") showScreen("library", false)
        } catch (e: Exception) {
            SweatchLog.write(this, "SAF selection failed; request=$requestCode", e)
            Toast.makeText(this, "Не удалось обработать выбор: ${e.message}", Toast.LENGTH_LONG).show()
        }
    }

    private fun scanGames() {
        games.clear()
        SweatchLog.write(this, "Library scan started")
        val raw = prefs.getString("games_folder_uri", null) ?: return
        try {
            val tree = Uri.parse(raw)
            val children = DocumentsContract.buildChildDocumentsUriUsingTree(
                tree, DocumentsContract.getTreeDocumentId(tree))
            contentResolver.query(children,
                arrayOf(DocumentsContract.Document.COLUMN_DOCUMENT_ID,
                    DocumentsContract.Document.COLUMN_DISPLAY_NAME,
                    DocumentsContract.Document.COLUMN_MIME_TYPE), null, null, null)?.use { cursor ->
                val idCol = cursor.getColumnIndex(DocumentsContract.Document.COLUMN_DOCUMENT_ID)
                val nameCol = cursor.getColumnIndex(DocumentsContract.Document.COLUMN_DISPLAY_NAME)
                val mimeCol = cursor.getColumnIndex(DocumentsContract.Document.COLUMN_MIME_TYPE)
                while (cursor.moveToNext()) {
                    val name = cursor.getString(nameCol) ?: continue
                    val ext = name.substringAfterLast('.', "").lowercase()
                    if (ext in listOf("nsp", "xci", "nro", "nso", "nca")) {
                        val documentId = cursor.getString(idCol)
                        val fileUri = DocumentsContract.buildDocumentUriUsingTree(tree, documentId)
                        games.add(GameEntry(name.substringBeforeLast('.', name), fileUri, ext))
                    }
                }
            }
        } catch (error: Exception) {
            SweatchLog.write(this, "Library scan failed", error)
        }
        SweatchLog.write(this, "Library scan completed; games=${games.size}")
    }

    private fun documentSize(uri: Uri): Long {
        contentResolver.query(uri, arrayOf(OpenableColumns.SIZE), null, null, null)?.use { cursor ->
            if (cursor.moveToFirst()) {
                val column = cursor.getColumnIndex(OpenableColumns.SIZE)
                if (column >= 0 && !cursor.isNull(column)) {
                    val size = cursor.getLong(column)
                    if (size > 0L) return size
                }
            }
        }
        val descriptorSize = contentResolver.openAssetFileDescriptor(uri, "r")?.use { it.length } ?: -1L
        if (descriptorSize > 0L) return descriptorSize
        throw IllegalStateException("Провайдер документов не сообщил размер NCA")
    }

    private fun readNcaHeader(uri: Uri): ByteArray {
        val header = ByteArray(0xC00)
        contentResolver.openInputStream(uri)?.use { input ->
            var offset = 0
            while (offset < header.size) {
                val count = input.read(header, offset, header.size - offset)
                if (count < 0) break
                if (count > 0) offset += count
            }
            if (offset != header.size) throw IllegalArgumentException("NCA обрезан: заголовок меньше 0xC00 байт")
        } ?: throw IllegalStateException("Не удалось открыть NCA")
        return header
    }

    private fun inspectGame(game: GameEntry) {
        SweatchLog.write(this, "Inspect game: ${game.name} (${game.extension})")
        try {
            if (game.extension == "nca") {
                val fileSize = documentSize(game.uri)
                val header = readNcaHeader(game.uri)
                try {
                    val prodUri = prefs.getString("prod_keys_uri", null)?.let(Uri::parse)
                        ?: throw IllegalStateException("Сначала выбери prod.keys")
                    val titleUri = prefs.getString("title_keys_uri", null)?.let(Uri::parse)
                        ?: throw IllegalStateException("Сначала выбери title.keys")
                    val prod = readKeyFile(prodUri)
                    try {
                        val title = readKeyFile(titleUri)
                        try { statusDialog(nativeInspectNca(header, fileSize, prod, title)) }
                        finally { title.fill(0) }
                    } finally { prod.fill(0) }
                } finally {
                    header.fill(0)
                }
                return
            }
            val bytes = contentResolver.openInputStream(game.uri)?.use { input ->
                val output = ByteArrayOutputStream()
                val buffer = ByteArray(64 * 1024)
                var total = 0
                while (true) {
                    val count = input.read(buffer)
                    if (count < 0) break
                    total += count
                    if (total > 256 * 1024 * 1024) throw IllegalArgumentException("Файл больше лимита 256 MiB")
                    output.write(buffer, 0, count)
                }
                output.toByteArray()
            } ?: throw IllegalStateException("Не удалось открыть файл")
            val result = when (game.extension) {
                "nsp" -> nativeInspectNsp(bytes)
                "nso" -> nativeInspectNso(bytes)
                else -> nativeInspectNro(bytes)
            }
            statusDialog(result)
        } catch (e: Exception) {
            SweatchLog.write(this, "Game inspection failed: ${game.name}", e)
            statusDialog("Ошибка чтения: ${e.message ?: "неизвестная ошибка"}")
        } catch (e: UnsatisfiedLinkError) {
            SweatchLog.write(this, "Native parser unavailable", e)
            statusDialog("Native parser недоступен: ${e.message}")
        }
    }

    private fun statusDialog(message: String) {
        val dialog = android.app.Dialog(this)
        val box = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(dp(22), dp(22), dp(22), dp(22))
            background = GradientDrawable().apply {
                setColor(0xFF17263B.toInt())
                cornerRadius = dp(24).toFloat()
                setStroke(dp(1), 0x66FFFFFF)
            }
        }
        box.addView(text("Информация об образе", 20f, Color.WHITE, true))
        box.addView(spacer(12))

        // Keep the diagnostic output in its own bounded viewport so action buttons
        // remain visible even when PRoot emits a very long log.
        val logScroll = ScrollView(this).apply {
            isFillViewport = false
            isVerticalScrollBarEnabled = true
            overScrollMode = View.OVER_SCROLL_IF_CONTENT_SCROLLS
            setBackgroundColor(0x22101828)
        }
        val logText = text(message, 13f, 0xFFD4E0EF.toInt()).apply {
            setTextIsSelectable(true)
            setPadding(dp(10), dp(10), dp(10), dp(10))
        }
        logScroll.addView(logText, ViewGroup.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT
        ))
        val logHeight = (resources.displayMetrics.heightPixels * 0.52f).toInt()
        box.addView(logScroll, LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, logHeight
        ))
        box.addView(spacer(14))
        box.addView(button("⧉  Скопировать весь лог", true) {
            val clipboard = getSystemService(CLIPBOARD_SERVICE) as ClipboardManager
            clipboard.setPrimaryClip(ClipData.newPlainText("Sweatch diagnostic log", message))
            Toast.makeText(this, "Весь лог скопирован", Toast.LENGTH_SHORT).show()
        })
        box.addView(spacer(8))
        box.addView(button("Закрыть", false) { dialog.dismiss() })
        dialog.setContentView(box)
        dialog.show()
        dialog.window?.setBackgroundDrawableResource(android.R.color.transparent)
        dialog.window?.setLayout(
            (resources.displayMetrics.widthPixels * 0.90f).toInt(),
            (resources.displayMetrics.heightPixels * 0.82f).toInt()
        )
    }
}