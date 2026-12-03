package com.mikipet.app

import android.app.Activity
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.graphics.Color
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.view.Gravity
import android.view.View
import android.widget.*
import org.json.JSONObject
import java.net.HttpURLConnection
import java.net.URL
import java.net.URLEncoder
import kotlin.concurrent.thread

class MainActivity : Activity() {
    private val bg = Color.rgb(13, 20, 34)
    private val panel = Color.rgb(28, 41, 60)
    private val mint = Color.rgb(140, 255, 181)
    private val white = Color.WHITE
    private val handler = Handler(Looper.getMainLooper())
    private var baseUrl = "http://192.168.4.1"
    private var mood = 0
    private var auto = true
    private var sleeping = false
    private var connected = false
    private lateinit var status: TextView
    private lateinit var preview: PetPreview
    private lateinit var ipInput: EditText
    private lateinit var alarmTime: EditText
    private lateinit var duration: Spinner
    private lateinit var autoLabel: TextView

    private val moodNames = arrayOf("HAPPY","SAD","ANGRY","SLEEPY","LOVE","SURPRISE","CRY","SUSPICIOUS","DIZZY","COOL")
    private val poll = object : Runnable {
        override fun run() {
            request("/status") { body ->
                val j = JSONObject(body)
                connected = j.optBoolean("wifi", false)
                autoLabel.text = if (auto) "AUTO MODE" else "MANUAL MODE"
                status.text = if (connected) "● DEVICE ONLINE  •  WiFi connected" else "● DEVICE REACHABLE  •  WiFi offline"
                status.setTextColor(if (connected) mint else Color.rgb(255,190,100))
                // Optional /state endpoint enables two-way sync with physical button changes.
                requestState()
                preview.invalidate()
            }
            handler.postDelayed(this, 2500)
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        window.statusBarColor = bg
        window.navigationBarColor = bg
        buildUi()
        handler.post(poll)
    }

    private fun dp(v: Int) = (v * resources.displayMetrics.density).toInt()
    private fun rounded(color: Int, radius: Int = 18): GradientDrawable =
        GradientDrawable().apply { setColor(color); cornerRadius = dp(radius).toFloat() }

    private fun text(s: String, size: Float, color: Int = white, bold: Boolean = false): TextView =
        TextView(this).apply {
            text = s; textSize = size; setTextColor(color)
            if (bold) setTypeface(null, Typeface.BOLD)
        }

    private fun button(s: String, action: () -> Unit): Button =
        Button(this).apply {
            text = s; textSize = 12f; isAllCaps = false
            setTextColor(white); background = rounded(Color.rgb(48,68,93), 12)
            setOnClickListener { action() }
        }

    private fun card(): LinearLayout = LinearLayout(this).apply {
        orientation = LinearLayout.VERTICAL
        setPadding(dp(16), dp(14), dp(16), dp(14))
        background = rounded(panel, 20)
    }

    private fun buildUi() {
        val root = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setBackgroundColor(bg)
            setPadding(dp(16), dp(12), dp(16), dp(12))
        }
        val scroll = ScrollView(this)
        val content = LinearLayout(this).apply { orientation = LinearLayout.VERTICAL }
        scroll.addView(content)
        root.addView(scroll, LinearLayout.LayoutParams(-1, 0, 1f))

        val logo = ImageView(this).apply {
            setImageResource(R.drawable.miki_logo)
            adjustViewBounds = true
            scaleType = ImageView.ScaleType.FIT_CENTER
            contentDescription = "MIKI logo"
        }
        content.addView(logo, LinearLayout.LayoutParams(-1, dp(92)))
        content.addView(text("DESK COMPANION CONTROL", 11f, Color.LTGRAY))
        status = text("Connecting to MIKI…", 13f, mint, true)
        status.setPadding(0, dp(12), 0, dp(12))
        content.addView(status)

        val connect = card()
        connect.addView(text("DEVICE CONNECTION", 13f, mint, true))
        ipInput = EditText(this).apply {
            setSingleLine(true); setText("192.168.1.100")
            hint = "ESP8266 IP address"
            setTextColor(white); setHintTextColor(Color.GRAY)
            setPadding(dp(10), 0, dp(10), 0); background = rounded(Color.rgb(17,27,42), 10)
        }
        connect.addView(ipInput, LinearLayout.LayoutParams(-1, dp(48)).apply { topMargin = dp(8) })
        connect.addView(button("CONNECT TO MIKI") {
            var host = ipInput.text.toString().trim()
            host = host.removePrefix("http://").removeSuffix("/")
            if (host.isNotBlank()) baseUrl = "http://$host"
            request("/ping") { status.text = "● Connected to $baseUrl"; status.setTextColor(mint) }
        })
        content.addView(connect)

        val pet = card()
        pet.addView(text("LIVE EYE PREVIEW", 13f, mint, true))
        preview = PetPreview(this)
        pet.addView(preview, LinearLayout.LayoutParams(-1, dp(150)).apply { topMargin = dp(8) })
        pet.addView(text("Preview mirrors controls sent from this app. For true live physical-button sync, add the optional /state endpoint from README.", 11f, Color.LTGRAY))
        content.addView(pet, LinearLayout.LayoutParams(-1, -2).apply { topMargin = dp(12) })

        val eyes = card()
        eyes.addView(text("EYE EXPRESSIONS", 13f, mint, true))
        val grid = GridLayout(this).apply { columnCount = 2 }
        moodNames.forEachIndexed { i, name ->
            val b = button("${arrayOf("😊","😢","😠","😴","😍","😳","😭","🤨","😵","😎")[i]}  $name") {
                mood = i; sleeping = false; preview.invalidate()
                send("/set?mood=$i")
            }
            grid.addView(b, GridLayout.LayoutParams().apply {
                width = 0; height = dp(48); columnSpec = GridLayout.spec(GridLayout.UNDEFINED, 1f)
                setMargins(dp(3), dp(3), dp(3), dp(3))
            })
        }
        eyes.addView(grid)
        val row = LinearLayout(this)
        row.addView(button("NEXT EYES") { mood = (mood + 1) % 10; preview.invalidate(); send("/next") }, LinearLayout.LayoutParams(0, dp(48), 1f))
        row.addView(button("AUTO / MANUAL") { auto = !auto; autoLabel.text = if (auto) "AUTO MODE" else "MANUAL MODE"; send("/auto") }, LinearLayout.LayoutParams(0, dp(48), 1f))
        eyes.addView(row)
        autoLabel = text("AUTO MODE", 11f, Color.LTGRAY)
        eyes.addView(autoLabel)
        content.addView(eyes, LinearLayout.LayoutParams(-1, -2).apply { topMargin = dp(12) })

        val alarm = card()
        alarm.addView(text("⏰  MIKI ALARM", 13f, mint, true))
        alarmTime = EditText(this).apply {
            setSingleLine(true); setText("07:00"); hint = "HH:MM"
            setTextColor(white); setHintTextColor(Color.GRAY); background = rounded(Color.rgb(17,27,42), 10)
        }
        alarm.addView(alarmTime, LinearLayout.LayoutParams(-1, dp(48)).apply { topMargin = dp(8) })
        duration = Spinner(this).apply {
            adapter = ArrayAdapter(this@MainActivity, android.R.layout.simple_spinner_dropdown_item, listOf("1 Hour" to "60", "2 Hours" to "120").map { it.first })
        }
        alarm.addView(duration, LinearLayout.LayoutParams(-1, dp(48)))
        val alarmRow = LinearLayout(this)
        alarmRow.addView(button("SET ALARM") { setAlarm() }, LinearLayout.LayoutParams(0, dp(48), 1f))
        alarmRow.addView(button("TURN OFF") { send("/alarmoff") }, LinearLayout.LayoutParams(0, dp(48), 1f))
        alarm.addView(alarmRow)
        content.addView(alarm, LinearLayout.LayoutParams(-1, -2).apply { topMargin = dp(12) })

        val settings = card()
        settings.addView(text("PET SETTINGS", 13f, mint, true))
        settings.addView(button("SLEEP") { sleeping = true; preview.invalidate(); send("/sleep") })
        settings.addView(button("WAKE UP") { sleeping = false; preview.invalidate(); send("/pet") })
        settings.addView(text("OLED BRIGHTNESS", 11f, Color.LTGRAY))
        val seek = SeekBar(this).apply {
            max = 245; progress = 245
            setOnSeekBarChangeListener(object : SeekBar.OnSeekBarChangeListener {
                override fun onProgressChanged(s: SeekBar?, p: Int, user: Boolean) { if (user) send("/brightness?value=${p + 10}") }
                override fun onStartTrackingTouch(s: SeekBar?) {}
                override fun onStopTrackingTouch(s: SeekBar?) {}
            })
        }
        settings.addView(seek)
        content.addView(settings, LinearLayout.LayoutParams(-1, -2).apply { topMargin = dp(12) })
        content.addView(text("MIKI PET  •  ESP8266 V5 COMPANION", 10f, Color.GRAY).apply { gravity = Gravity.CENTER; setPadding(0, dp(18), 0, dp(12)) })
        setContentView(root)
    }

    private fun request(path: String, done: ((String) -> Unit)? = null) {
        thread {
            var result = ""
            try {
                val c = (URL(baseUrl + path).openConnection() as HttpURLConnection)
                c.connectTimeout = 2500; c.readTimeout = 2500; c.requestMethod = "GET"
                result = c.inputStream.bufferedReader().use { it.readText() }
                c.disconnect()
            } catch (_: Exception) { }
            runOnUiThread {
                if (result.isBlank()) {
                    status.text = "● MIKI not reachable — check IP / WiFi"
                    status.setTextColor(Color.rgb(255,150,130))
                } else done?.invoke(result)
            }
        }
    }

    private fun requestState() {
        thread {
            try {
                val c = (URL(baseUrl + "/state").openConnection() as HttpURLConnection)
                c.connectTimeout = 1500; c.readTimeout = 1500
                val body = c.inputStream.bufferedReader().use { it.readText() }
                c.disconnect()
                val j = JSONObject(body)
                runOnUiThread {
                    mood = j.optInt("mood", mood).coerceIn(0, 9)
                    auto = j.optBoolean("auto", auto)
                    sleeping = j.optBoolean("sleep", sleeping)
                    autoLabel.text = if (auto) "AUTO MODE" else "MANUAL MODE"
                    preview.invalidate()
                }
            } catch (_: Exception) {
                // Keep local preview working with the original V5 firmware.
            }
        }
    }

    private fun send(path: String) = request(path)
    private fun setAlarm() {
        val t = alarmTime.text.toString().trim()
        if (!Regex("""^\d{2}:\d{2}$""").matches(t)) {
            Toast.makeText(this, "Enter time as HH:MM", Toast.LENGTH_SHORT).show(); return
        }
        val d = if (duration.selectedItemPosition == 0) 60 else 120
        request("/setalarm?time=${URLEncoder.encode(t, "UTF-8")}&duration=$d") {
            Toast.makeText(this, "Alarm set: $t", Toast.LENGTH_SHORT).show()
        }
    }

    override fun onDestroy() { handler.removeCallbacks(poll); super.onDestroy() }

    inner class PetPreview(ctx: android.content.Context) : View(ctx) {
        private val p = android.graphics.Paint(3)
        override fun onDraw(c: android.graphics.Canvas) {
            super.onDraw(c)
            c.drawColor(Color.rgb(17,27,42))
            val w = width.toFloat(); val h = height.toFloat()
            p.color = Color.WHITE
            val eyeTop = h * .28f
            val eyeH = if (sleeping || mood == 3) 7f else h * .48f
            val eyeW = w * .32f
            val left = w * .12f; val right = w * .56f
            c.drawRoundRect(left, eyeTop, left + eyeW, eyeTop + eyeH, 24f, 24f, p)
            c.drawRoundRect(right, eyeTop, right + eyeW, eyeTop + eyeH, 24f, 24f, p)
            if (!sleeping && mood != 3) {
                p.color = Color.BLACK
                val r = if (mood == 5) 15f else 11f
                val xoff = if (mood == 7) 13f else 0f
                val yoff = if (mood == 1) -7f else if (mood == 2) 7f else 0f
                c.drawCircle(left + eyeW/2 + xoff, eyeTop + eyeH/2 + yoff, r, p)
                c.drawCircle(right + eyeW/2 + xoff, eyeTop + eyeH/2 + yoff, r, p)
            }
            p.color = mint; p.textSize = 22f; p.textAlign = android.graphics.Paint.Align.CENTER
            c.drawText(if (sleeping) "ZZZ" else moodNames[mood], w/2, h - 12f, p)
        }
    }
}
