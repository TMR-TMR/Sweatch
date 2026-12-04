package app.sweatch.android

import android.app.Activity
import android.content.Intent
import android.graphics.Color
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.net.Uri
import android.os.Bundle
import android.view.Gravity
import android.view.View
import java.io.ByteArrayOutputStream
import android.widget.ArrayAdapter
import android.widget.Button
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.Spinner
import android.widget.TextView
import android.widget.Toast

class MainActivity : Activity() {
    private lateinit var root: LinearLayout
    private lateinit var content: LinearLayout
    private lateinit var status: TextView
    private lateinit var themeSpinner: Spinner
    private val themes = listOf("Liquid Glass", "Material", "Sweatch Classic")
    private val prefs by lazy { getSharedPreferences("sweatch_settings", MODE_PRIVATE) }

    external fun nativeInspectNro(data: ByteArray): String
    external fun nativeInspectNsp(data: ByteArray): String
    external fun nativeInspectNso(data: ByteArray): String

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        try { System.loadLibrary("sweatch_jni") } catch (_: UnsatisfiedLinkError) {
            Toast.makeText(this, "Native core не загрузился", Toast.LENGTH_LONG).show()
        }
        buildUi()
        applyTheme(prefs.getString("theme", "Liquid Glass") ?: "Liquid Glass")
    }

    private fun dp(v: Int) = (v * resources.displayMetrics.density).toInt()

    private fun panel(color: Int, stroke: Int, radius: Float): GradientDrawable =
        GradientDrawable().apply {
            setColor(color)
            cornerRadius = dp(radius.toInt()).toFloat()
            setStroke(dp(1), stroke)
        }

    private fun label(text: String, size: Float, color: Int, bold: Boolean = false): TextView =
        TextView(this).apply {
            this.text = text
            textSize = size
            setTextColor(color)
            if (bold) typeface = Typeface.create("sans-serif", Typeface.BOLD)
            setPadding(dp(2), dp(4), dp(2), dp(4))
        }

    private fun buildUi() {
        val scroll = ScrollView(this)
        root = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(dp(20), dp(24), dp(20), dp(28))
        }
        scroll.addView(root)
        setContentView(scroll)

        root.addView(label("SWEATCH", 13f, Color.LTGRAY, true))
        root.addView(label("Virtual console lab", 30f, Color.WHITE, true))
        root.addView(label("Экспериментальный загрузчик форматов Switch: NRO / NSP / NSO", 14f, 0xFFB8C2D3.toInt()))
        root.addView(space(18))

        val card = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(dp(16), dp(16), dp(16), dp(16))
        }
        card.background = panel(0x22FFFFFF, 0x55FFFFFF, 22f)
        card.addView(label("Библиотека", 20f, Color.WHITE, true))
        card.addView(label("Выберите NRO, NSP или NSO для проверки структуры и списка файлов.", 14f, 0xFFD2D9E5.toInt()))
        val choose = Button(this).apply {
            text = "Выбрать NRO-файл"
            setOnClickListener { chooseNro() }
        }
        card.addView(choose)
        val chooseNsp = Button(this).apply {
            text = "Проверить NSP-контейнер"
            setOnClickListener { chooseNsp() }
        }
        card.addView(chooseNsp)
        val chooseNso = Button(this).apply {
            text = "Проверить NSO-файл"
            setOnClickListener { chooseNso() }
        }
        card.addView(chooseNso)
        root.addView(card)
        root.addView(space(14))

        val details = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(dp(16), dp(16), dp(16), dp(16))
            background = panel(0x1EFFFFFF, 0x44FFFFFF, 18f)
        }
        details.addView(label("Проверка образа", 18f, Color.WHITE, true))
        status = label("Ожидание файла", 14f, 0xFFD2D9E5.toInt())
        details.addView(status)
        root.addView(details)
        root.addView(space(20))

        root.addView(label("Внешний вид", 19f, Color.WHITE, true))
        themeSpinner = Spinner(this)
        themeSpinner.adapter = ArrayAdapter(this, android.R.layout.simple_spinner_dropdown_item, themes)
        themeSpinner.setSelection(themes.indexOf(prefs.getString("theme", "Liquid Glass")).coerceAtLeast(0))
        themeSpinner.onItemSelectedListener = object : android.widget.AdapterView.OnItemSelectedListener {
            override fun onNothingSelected(parent: android.widget.AdapterView<*>?) {}
            override fun onItemSelected(parent: android.widget.AdapterView<*>?, view: View?, position: Int, id: Long) {
                val theme = themes[position]
                if (prefs.getString("theme", "Liquid Glass") != theme) {
                    prefs.edit().putString("theme", theme).apply()
                    applyTheme(theme)
                }
            }
        }
        root.addView(themeSpinner)
        root.addView(label("Liquid Glass установлен по умолчанию. Выбор сохраняется между запусками.", 12f, 0xFFADB8C8.toInt()))
        root.addView(space(20))
        root.addView(label("Статус эмуляции", 18f, Color.WHITE, true))
        root.addView(label("Это пока не эмулятор, запускающий игры. Сейчас проверяются контейнер NSP/PFS0 и заголовки NRO0/NSO0. NCA-дешифрование, загрузка процесса, ARM64 execution, Horizon OS и GPU ещё не реализованы.", 13f, 0xFFFFD6A0.toInt()))
    }

    private fun space(height: Int) = View(this).apply { layoutParams = LinearLayout.LayoutParams(1, dp(height)) }

    private fun chooseNso() {
        val intent = Intent(Intent.ACTION_OPEN_DOCUMENT).apply {
            addCategory(Intent.CATEGORY_OPENABLE)
            type = "application/octet-stream"
        }
        startActivityForResult(intent, 43)
    }

    private fun chooseNsp() {
        val intent = Intent(Intent.ACTION_OPEN_DOCUMENT).apply {
            addCategory(Intent.CATEGORY_OPENABLE)
            type = "application/octet-stream"
        }
        startActivityForResult(intent, 42)
    }

    private fun chooseNro() {
        val intent = Intent(Intent.ACTION_OPEN_DOCUMENT).apply {
            addCategory(Intent.CATEGORY_OPENABLE)
            type = "application/octet-stream"
        }
        startActivityForResult(intent, 41)
    }

    @Deprecated("Legacy result API retained for broad Android compatibility")
    override fun onActivityResult(requestCode: Int, resultCode: Int, data: Intent?) {
        super.onActivityResult(requestCode, resultCode, data)
        if ((requestCode != 41 && requestCode != 42 && requestCode != 43) || resultCode != RESULT_OK) return
        val uri: Uri = data?.data ?: return
        try {
            val bytes = contentResolver.openInputStream(uri)?.use { input ->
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
            val result = when (requestCode) { 42 -> nativeInspectNsp(bytes); 43 -> nativeInspectNso(bytes); else -> nativeInspectNro(bytes) }
            status.text = result
        } catch (e: Exception) {
            status.text = "Ошибка чтения: ${e.message ?: "неизвестная ошибка"}"
        } catch (e: UnsatisfiedLinkError) {
            status.text = "Native parser недоступен: ${e.message}"
        }
    }

    private fun applyTheme(theme: String) {
        val bg = when (theme) {
            "Material" -> 0xFF101820.toInt()
            "Sweatch Classic" -> 0xFF171717.toInt()
            else -> 0xFF111827.toInt()
        }
        val accent = when (theme) {
            "Material" -> 0xFF6750A4.toInt()
            "Sweatch Classic" -> 0xFF3A86FF.toInt()
            else -> 0xFF8BD8FF.toInt()
        }
        root.setBackgroundColor(bg)
        root.background = GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM, intArrayOf(
            if (theme == "Liquid Glass") 0xFF24364C.toInt() else bg,
            bg,
            if (theme == "Liquid Glass") 0xFF0B1020.toInt() else bg
        ))
        window.statusBarColor = bg
        window.navigationBarColor = bg
        window.decorView.systemUiVisibility = 0
        if (::status.isInitialized) status.setTextColor(accent)
    }
}
