# MIKI PET Android App

Native Android companion app for the ESP8266 MIKI DESK PET V5 firmware.

## Open and build
1. Install Android Studio.
2. Choose **Open** and select this `MIKIPetAndroid` folder.
3. Let Gradle sync complete (Android Studio may download Gradle/Android dependencies).
4. Connect an Android phone with USB debugging enabled, or use an emulator.
5. Press **Run**. To create an APK: **Build → Build Bundle(s) / APK(s) → Build APK(s)**.

## Connect to ESP8266
- Put the phone and ESP8266 on the same Wi-Fi network.
- Enter the ESP8266 IP printed in Arduino Serial Monitor (for example `192.168.1.100`) in the app.
- Tap **CONNECT TO MIKI**.
- If your firmware is configured as an access point instead, connect the phone to that ESP8266 network and enter its AP IP (commonly `192.168.4.1`).

## V5 API used
`/ping`, `/status`, `/set?mood=0..9`, `/next`, `/auto`, `/pet`, `/sleep`,
`/setalarm?time=HH:MM&duration=60|120`, `/alarmoff`, `/brightness?value=10..255`.

## Live preview limitation and optional firmware endpoint
Your V5 `/status` response does not include the current mood, auto/manual state, or sleep state. This app previews the expression sent from the app, but it cannot detect a physical-button mood change made directly on the device. For true two-way live sync, add this route inside `setupWeb()` before `server.begin()`:

```cpp
server.on("/state", []() {
  markPhoneConnected();
  String j = "{";
  j += "\\"mood\\":" + String(mood);
  j += ",\\"auto\\":" + String(autoMode ? "true" : "false");
  j += ",\\"sleep\\":" + String(sleepMode ? "true" : "false");
  j += ",\\"alarmEnabled\\":" + String(alarmEnabled ? "true" : "false");
  j += "}";
  server.send(200, "application/json", j);
});
```

The app remains compatible with the original V5 API without that optional endpoint. If `/state` is absent, the preview still follows commands sent from the app, but cannot see changes made with the physical button.

## Notes
- This is an Android Studio source project, not a precompiled APK.
- HTTP is used because the ESP8266 web server in V5 serves plain HTTP on the local network.
- Keep the ESP8266 password private; do not expose the device to the public internet without proper security.
