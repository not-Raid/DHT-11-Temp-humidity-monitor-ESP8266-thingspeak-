#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <ESP8266WebServer.h>
#include <EEPROM.h>
#include <DHT11.h>

// Default WiFi Credentials (kept as provided; editable & saved via web UI)
const char* DEFAULT_SSID_PRIMARY     = "YOUR_PRIMARY_SSID";
const char* DEFAULT_PASSWORD_PRIMARY = "YOUR_PRIMARY_PASSWORD";
const char* DEFAULT_SSID_SECONDARY   = "YOUR_SECONDARY_SSID";
const char* DEFAULT_PASSWORD_SECONDARY = "YOUR_SECONDARY_PASSWORD";

// ThingSpeak API (kept as provided)
const char* server = "http://api.thingspeak.com/update";
const char* apiKey = "YOUR_THINGSPEAK_WRITE_API_KEY";

// ESP8266 Broadcast AP settings
const char* AP_SSID = "ESP8266-Weather-Debug";
const char* AP_PASS = "12345678"; // Set to "" for open AP if preferred

// Default DHT11 pin (editable & saved via web UI)
const int DEFAULT_DHT_PIN = 2; // GPIO2 (D4 on NodeMCU)

// EEPROM layout
struct ConfigData {
    uint32_t magic;
    char ssid1[33];
    char pass1[65];
    char ssid2[33];
    char pass2[65];
    int dhtPin;
};

const uint32_t CONFIG_MAGIC = 0xD11E8266;
const int EEPROM_SIZE = sizeof(ConfigData);

ConfigData cfg;
DHT11* dht11 = nullptr;
ESP8266WebServer webServer(80);

// Upload timing (15 minutes)
const unsigned long UPLOAD_INTERVAL_MS = 900000UL;
const unsigned long RETRY_INTERVAL_MS  = 30000UL;

unsigned long lastUploadAttempt = 0;
bool firstRun = true;

// Debug & telemetry state
int lastTemp = 0;
int lastHum = 0;
bool hasValidReading = false;
String lastSensorStatus = "Not read yet";

String lastSendResult = "Never sent";
int lastHttpCode = 0;
unsigned long lastSendMillis = 0;
bool hasSentOnce = false;
String statusBanner = "";

String formatDuration(unsigned long ms) {
    unsigned long totalSec = ms / 1000UL;
    unsigned long days = totalSec / 86400UL;
    unsigned long hrs  = (totalSec % 86400UL) / 3600UL;
    unsigned long mins = (totalSec % 3600UL) / 60UL;
    unsigned long secs = totalSec % 60UL;

    String out = "";
    if (days > 0) out += String(days) + "d ";
    if (hrs > 0 || days > 0) out += String(hrs) + "h ";
    if (mins > 0 || hrs > 0 || days > 0) out += String(mins) + "m ";
    out += String(secs) + "s";
    return out;
}

String htmlEscape(const String& s) {
    String out = s;
    out.replace("&", "&amp;");
    out.replace("<", "&lt;");
    out.replace(">", "&gt;");
    out.replace("\"", "&quot;");
    return out;
}

void applyDHTPin(int pin) {
    cfg.dhtPin = pin;
    if (dht11 != nullptr) {
        delete dht11;
        dht11 = nullptr;
    }
    dht11 = new DHT11(cfg.dhtPin);
    lastSensorStatus = "Initialized on GPIO" + String(cfg.dhtPin);
}

void saveConfig() {
    cfg.magic = CONFIG_MAGIC;
    EEPROM.begin(EEPROM_SIZE);
    EEPROM.put(0, cfg);
    EEPROM.commit();
    EEPROM.end();
}

void loadConfig() {
    EEPROM.begin(EEPROM_SIZE);
    EEPROM.get(0, cfg);
    EEPROM.end();

    if (cfg.magic != CONFIG_MAGIC || cfg.dhtPin < 0 || cfg.dhtPin > 16) {
        cfg.magic = CONFIG_MAGIC;
        strlcpy(cfg.ssid1, DEFAULT_SSID_PRIMARY, sizeof(cfg.ssid1));
        strlcpy(cfg.pass1, DEFAULT_PASSWORD_PRIMARY, sizeof(cfg.pass1));
        strlcpy(cfg.ssid2, DEFAULT_SSID_SECONDARY, sizeof(cfg.ssid2));
        strlcpy(cfg.pass2, DEFAULT_PASSWORD_SECONDARY, sizeof(cfg.pass2));
        cfg.dhtPin = DEFAULT_DHT_PIN;
        saveConfig();
    }
}

void startSoftAP() {
    if (strlen(AP_PASS) >= 8) {
        WiFi.softAP(AP_SSID, AP_PASS);
    } else {
        WiFi.softAP(AP_SSID);
    }
    Serial.print("AP Broadcasting: ");
    Serial.print(AP_SSID);
    Serial.print(" | AP IP: ");
    Serial.println(WiFi.softAPIP());
}

bool tryConnectSSID(const char* ssid, const char* password, int maxAttempts = 12) {
    if (ssid == nullptr || strlen(ssid) == 0) return false;

    Serial.print("Connecting to WiFi: ");
    Serial.println(ssid);
    WiFi.begin(ssid, password);

    int attempts = 0;
    while (WiFi.status() != WL_CONNECTED && attempts < maxAttempts) {
        webServer.handleClient();
        delay(500);
        webServer.handleClient();
        delay(500);
        Serial.print(".");
        attempts++;
    }
    Serial.println();
    return WiFi.status() == WL_CONNECTED;
}

void ensureWiFiConnected(bool forceReconnect = false) {
    WiFi.mode(WIFI_AP_STA);
    WiFi.setAutoReconnect(true);

    if (WiFi.softAPIP() == IPAddress(0, 0, 0, 0)) {
        startSoftAP();
    }

    if (!forceReconnect && WiFi.status() == WL_CONNECTED) return;

    if (forceReconnect && WiFi.status() == WL_CONNECTED) {
        WiFi.disconnect();
    }

    if (tryConnectSSID(cfg.ssid1, cfg.pass1)) {
        Serial.print("Connected to primary WiFi. STA IP: ");
        Serial.println(WiFi.localIP());
        return;
    }

    Serial.println("Primary WiFi failed! Trying secondary WiFi...");
    if (tryConnectSSID(cfg.ssid2, cfg.pass2)) {
        Serial.print("Connected to secondary WiFi. STA IP: ");
        Serial.println(WiFi.localIP());
        return;
    }

    Serial.println("Failed to connect to any STA WiFi network.");
}

bool isValidDHT11Reading(int temp, int hum) {
    return (temp >= -10 && temp <= 60) && (hum >= 5 && hum <= 98);
}

bool readSensorNow() {
    if (dht11 == nullptr) {
        applyDHTPin(cfg.dhtPin);
    }

    int temperature = 0;
    int humidity = 0;
    int result = dht11->readTemperatureHumidity(temperature, humidity);

    if (result == 0) {
        Serial.print("Temperature: ");
        Serial.print(temperature);
        Serial.print(" °C\tHumidity: ");
        Serial.print(humidity);
        Serial.println(" %");

        if (isValidDHT11Reading(temperature, humidity)) {
            lastTemp = temperature;
            lastHum = humidity;
            hasValidReading = true;
            lastSensorStatus = "OK";
            return true;
        } else {
            lastSensorStatus = "Out-of-range (" + String(temperature) + "C, " + String(humidity) + "%)";
            Serial.println("Ignored out-of-range DHT11 reading.");
            return false;
        }
    } else {
        lastSensorStatus = DHT11::getErrorString(result);
        Serial.print("DHT11 error: ");
        Serial.println(lastSensorStatus);
        return false;
    }
}

bool sendToThingSpeak(int temperature, int humidity) {
    lastSendMillis = millis();
    hasSentOnce = true;

    if (WiFi.status() != WL_CONNECTED) {
        lastSendResult = "FAILED (WiFi not connected)";
        lastHttpCode = -1;
        Serial.println("WiFi not connected; skipping upload.");
        return false;
    }

    WiFiClient client;
    HTTPClient http;

    String url = String(server) + "?api_key=" + apiKey +
                 "&field1=" + String(temperature) +
                 "&field2=" + String(humidity);

    http.setTimeout(10000);
    if (!http.begin(client, url)) {
        lastSendResult = "FAILED (HTTP begin failed)";
        lastHttpCode = -2;
        Serial.println("HTTP begin failed.");
        return false;
    }

    int httpResponseCode = http.GET();
    http.end();
    lastHttpCode = httpResponseCode;

    if (httpResponseCode > 0) {
        Serial.print("ThingSpeak HTTP Response: ");
        Serial.println(httpResponseCode);
        if (httpResponseCode == HTTP_CODE_OK) {
            lastSendResult = "SENT (OK)";
            return true;
        } else {
            lastSendResult = "FAILED (HTTP " + String(httpResponseCode) + ")";
            return false;
        }
    } else {
        String errStr = http.errorToString(httpResponseCode);
        lastSendResult = "FAILED (" + errStr + ")";
        Serial.print("Error sending data: ");
        Serial.println(errStr);
        return false;
    }
}

void triggerMeasurementAndSend() {
    lastUploadAttempt = millis();
    firstRun = false;

    bool okRead = readSensorNow();
    if (okRead) {
        bool okSend = sendToThingSpeak(lastTemp, lastHum);
        if (!okSend) {
            lastUploadAttempt = millis() - (UPLOAD_INTERVAL_MS - RETRY_INTERVAL_MS);
        }
    } else {
        lastUploadAttempt = millis() - (UPLOAD_INTERVAL_MS - RETRY_INTERVAL_MS);
    }
}

String buildDashboardHTML() {
    unsigned long now = millis();
    String staStatus = (WiFi.status() == WL_CONNECTED)
        ? ("Connected (" + WiFi.SSID() + " - " + WiFi.localIP().toString() + ")")
        : "Disconnected";

    String lastSentAgo = hasSentOnce ? (formatDuration(now - lastSendMillis) + " ago") : "Never";
    String tempText = hasValidReading ? (String(lastTemp) + " &deg;C") : "--";
    String humText  = hasValidReading ? (String(lastHum) + " %") : "--";

    String html = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>ESP8266 DHT11 Debug</title>
<style>
  body { font-family: Arial, sans-serif; max-width: 640px; margin: 20px auto; padding: 0 14px; background: #12151c; color: #e8ecf1; }
  .card { background: #1b202b; border: 1px solid #2c3445; border-radius: 10px; padding: 16px; margin-bottom: 16px; }
  h2 { margin: 0 0 12px 0; font-size: 1.2rem; color: #7cc4fa; }
  .row { display: flex; justify-content: space-between; padding: 6px 0; border-bottom: 1px solid #262d3d; font-size: 0.95rem; }
  .row:last-child { border-bottom: none; }
  .lbl { color: #9aa6b8; }
  .val { font-weight: bold; text-align: right; }
  label { display: block; margin-top: 10px; font-size: 0.9rem; color: #b9c4d4; }
  input[type="text"], input[type="number"] { width: 100%; box-sizing: border-box; padding: 8px 10px; margin-top: 4px; border-radius: 6px; border: 1px solid #384257; background: #11151d; color: #fff; }
  button { margin-top: 14px; padding: 10px 16px; border: none; border-radius: 6px; background: #2b82f6; color: #fff; font-weight: bold; cursor: pointer; }
  button.sec { background: #2d3748; margin-left: 8px; }
  .banner { background: #1f3d2b; border: 1px solid #2f6f49; color: #b7f7ce; padding: 10px 14px; border-radius: 8px; margin-bottom: 14px; }
  .note { font-size: 0.8rem; color: #8c99ad; margin-top: 8px; }
  .toggle-wrap { display: inline-flex; align-items: center; gap: 6px; margin-left: 10px; font-size: 0.9rem; color: #b9c4d4; cursor: pointer; }
</style>
</head>
<body>
)rawliteral";

    if (statusBanner.length() > 0) {
        html += "<div class=\"banner\">" + htmlEscape(statusBanner) + "</div>";
        statusBanner = "";
    }

    html += "<div class=\"card\"><h2>Live Status &amp; Telemetry</h2>";
    html += "<div class=\"row\"><span class=\"lbl\">Uptime</span><span class=\"val\">" + formatDuration(now) + "</span></div>";
    html += "<div class=\"row\"><span class=\"lbl\">AP Network</span><span class=\"val\">" + htmlEscape(String(AP_SSID)) + " (" + WiFi.softAPIP().toString() + ")</span></div>";
    html += "<div class=\"row\"><span class=\"lbl\">STA WiFi</span><span class=\"val\">" + htmlEscape(staStatus) + "</span></div>";
    html += "<div class=\"row\"><span class=\"lbl\">Current Temperature</span><span class=\"val\">" + tempText + "</span></div>";
    html += "<div class=\"row\"><span class=\"lbl\">Current Humidity</span><span class=\"val\">" + humText + "</span></div>";
    html += "<div class=\"row\"><span class=\"lbl\">Sensor State</span><span class=\"val\">" + htmlEscape(lastSensorStatus) + "</span></div>";
    html += "<div class=\"row\"><span class=\"lbl\">Last Upload Status</span><span class=\"val\">" + htmlEscape(lastSendResult) + "</span></div>";
    html += "<div class=\"row\"><span class=\"lbl\">Last HTTP Code</span><span class=\"val\">" + String(lastHttpCode) + "</span></div>";
    html += "<div class=\"row\"><span class=\"lbl\">Last Data Send</span><span class=\"val\">" + htmlEscape(lastSentAgo) + "</span></div>";
    html += "<form method=\"POST\" action=\"/force-send\" style=\"display:inline;\"><button type=\"submit\">Read &amp; Send Now</button></form>";
    html += "<button type=\"button\" class=\"sec\" onclick=\"location.reload();\">Refresh</button>";
    html += "<label class=\"toggle-wrap\"><input type=\"checkbox\" id=\"autoRefreshToggle\" checked> Auto-refresh (2s)</label>";
    html += "</div>";

    html += "<div class=\"card\"><h2>Wi-Fi &amp; Pin Configuration</h2>";
    html += "<form method=\"POST\" action=\"/save\">";
    html += "<label>Primary Wi-Fi SSID</label><input type=\"text\" name=\"ssid1\" value=\"" + htmlEscape(String(cfg.ssid1)) + "\" maxlength=\"32\">";
    html += "<label>Primary Wi-Fi Password</label><input type=\"text\" name=\"pass1\" value=\"" + htmlEscape(String(cfg.pass1)) + "\" maxlength=\"64\">";
    html += "<label>Secondary Wi-Fi SSID</label><input type=\"text\" name=\"ssid2\" value=\"" + htmlEscape(String(cfg.ssid2)) + "\" maxlength=\"32\">";
    html += "<label>Secondary Wi-Fi Password</label><input type=\"text\" name=\"pass2\" value=\"" + htmlEscape(String(cfg.pass2)) + "\" maxlength=\"64\">";
    html += "<label>DHT11 GPIO Pin (e.g. 2 = D4, 5 = D1, 4 = D2)</label><input type=\"number\" name=\"dhtpin\" min=\"0\" max=\"16\" value=\"" + String(cfg.dhtPin) + "\">";
    html += "<button type=\"submit\">Save &amp; Apply</button>";
    html += "<div class=\"note\">Settings save to EEPROM. Auto-refresh pauses while typing in a field.</div>";
    html += "</form></div>";

    html += R"rawliteral(
<script>
(function() {
  const toggle = document.getElementById("autoRefreshToggle");
  setInterval(function() {
    const active = document.activeElement;
    const isEditing = active && (active.tagName === "INPUT" && active.type !== "checkbox");
    if (toggle && toggle.checked && !isEditing) {
      location.reload();
    }
  }, 2000);
})();
</script>
</body></html>
)rawliteral";

    return html;
}

void handleRoot() {
    webServer.send(200, "text/html", buildDashboardHTML());
}

void handleSave() {
    if (webServer.hasArg("ssid1")) {
        strlcpy(cfg.ssid1, webServer.arg("ssid1").c_str(), sizeof(cfg.ssid1));
    }
    if (webServer.hasArg("pass1")) {
        strlcpy(cfg.pass1, webServer.arg("pass1").c_str(), sizeof(cfg.pass1));
    }
    if (webServer.hasArg("ssid2")) {
        strlcpy(cfg.ssid2, webServer.arg("ssid2").c_str(), sizeof(cfg.ssid2));
    }
    if (webServer.hasArg("pass2")) {
        strlcpy(cfg.pass2, webServer.arg("pass2").c_str(), sizeof(cfg.pass2));
    }
    if (webServer.hasArg("dhtpin")) {
        int newPin = webServer.arg("dhtpin").toInt();
        if (newPin >= 0 && newPin <= 16 && newPin != cfg.dhtPin) {
            applyDHTPin(newPin);
        }
    }

    saveConfig();
    statusBanner = "Saved configuration to EEPROM. Reconnecting Wi-Fi...";
    webServer.sendHeader("Location", "/");
    webServer.send(303);

    ensureWiFiConnected(true);
}

void handleForceSend() {
    triggerMeasurementAndSend();
    statusBanner = "Triggered manual sensor read & ThingSpeak upload.";
    webServer.sendHeader("Location", "/");
    webServer.send(303);
}

void setupWebServer() {
    webServer.on("/", HTTP_GET, handleRoot);
    webServer.on("/save", HTTP_POST, handleSave);
    webServer.on("/force-send", HTTP_POST, handleForceSend);
    webServer.onNotFound(handleRoot);
    webServer.begin();
    Serial.println("Local debug server started at http://192.168.4.1");
}

void setup() {
    Serial.begin(115200);
    delay(200);

    loadConfig();
    applyDHTPin(cfg.dhtPin);

    WiFi.mode(WIFI_AP_STA);
    startSoftAP();
    setupWebServer();
    ensureWiFiConnected(false);
}

void loop() {
    webServer.handleClient();

    unsigned long now = millis();

    if (WiFi.status() != WL_CONNECTED) {
        ensureWiFiConnected(false);
        webServer.handleClient();
    }

    unsigned long waitTime = firstRun ? 0 : UPLOAD_INTERVAL_MS;
    if (firstRun || (now - lastUploadAttempt >= waitTime)) {
        triggerMeasurementAndSend();
    }

    webServer.handleClient();
    yield();
}
