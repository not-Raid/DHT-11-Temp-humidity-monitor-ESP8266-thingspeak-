#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <DHT11.h>

// Primary and Secondary WiFi Credentials
const char* ssid_primary = "YOUR_PRIMARY_SSID";
const char* password_primary = "YOUR_PRIMARY_PASSWORD";

const char* ssid_secondary = "YOUR_SECONDARY_SSID";
const char* password_secondary = "YOUR_SECONDARY_PASSWORD";

// ThingSpeak API
const char* server = "http://api.thingspeak.com/update";
const char* apiKey = "YOUR_THINGSPEAK_WRITE_API_KEY";

// DHT11 sensor setup
#define DHT_PIN 2 // GPIO2 (D4 on NodeMCU)
DHT11 dht11(DHT_PIN);

// Upload every 15 minutes (ThingSpeak free tier minimum is ~15 seconds, 15 min is standard)
const unsigned long UPLOAD_INTERVAL_MS = 900000UL;
const unsigned long RETRY_INTERVAL_MS  = 30000UL;

unsigned long lastUploadAttempt = 0;
bool firstRun = true;

bool tryConnectSSID(const char* ssid, const char* password, int maxAttempts = 15) {
    if (ssid == nullptr || strlen(ssid) == 0) return false;

    Serial.print("Connecting to WiFi: ");
    Serial.println(ssid);
    WiFi.begin(ssid, password);

    int attempts = 0;
    while (WiFi.status() != WL_CONNECTED && attempts < maxAttempts) {
        delay(1000);
        Serial.print(".");
        attempts++;
    }
    Serial.println();
    return WiFi.status() == WL_CONNECTED;
}

void ensureWiFiConnected() {
    if (WiFi.status() == WL_CONNECTED) return;

    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);

    if (tryConnectSSID(ssid_primary, password_primary)) {
        Serial.print("Connected to primary WiFi. IP: ");
        Serial.println(WiFi.localIP());
        return;
    }

    Serial.println("Primary WiFi failed! Trying secondary WiFi...");
    if (tryConnectSSID(ssid_secondary, password_secondary)) {
        Serial.print("Connected to secondary WiFi. IP: ");
        Serial.println(WiFi.localIP());
        return;
    }

    Serial.println("Failed to connect to any WiFi network.");
}

bool isValidDHT11Reading(int temp, int hum) {
    // Typical DHT11 operating range: 0-50 C, 20-90% RH (allow wider margin for noisy modules)
    return (temp >= -10 && temp <= 60) && (hum >= 5 && hum <= 98);
}

bool sendToThingSpeak(int temperature, int humidity) {
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("WiFi not connected; skipping upload.");
        return false;
    }

    WiFiClient client;
    HTTPClient http;

    String url = String(server) + "?api_key=" + apiKey +
                 "&field1=" + String(temperature) +
                 "&field2=" + String(humidity);

    http.setTimeout(10000); // 10s network timeout
    if (!http.begin(client, url)) {
        Serial.println("HTTP begin failed.");
        return false;
    }

    int httpResponseCode = http.GET();
    http.end();

    if (httpResponseCode > 0) {
        Serial.print("ThingSpeak HTTP Response: ");
        Serial.println(httpResponseCode);
        // ThingSpeak returns entry ID (> 0) on success, or 0 if rate-limited/invalid
        return (httpResponseCode == HTTP_CODE_OK);
    } else {
        Serial.print("Error sending data: ");
        Serial.println(http.errorToString(httpResponseCode));
        return false;
    }
}

void setup() {
    Serial.begin(115200);
    delay(200);
    ensureWiFiConnected();
}

void loop() {
    unsigned long now = millis();

    // Keep WiFi alive if it drops
    if (WiFi.status() != WL_CONNECTED) {
        ensureWiFiConnected();
    }

    unsigned long waitTime = firstRun ? 0 : UPLOAD_INTERVAL_MS;
    if (firstRun || (now - lastUploadAttempt >= waitTime)) {
        firstRun = false;
        lastUploadAttempt = now;

        int temperature = 0;
        int humidity = 0;
        int result = dht11.readTemperatureHumidity(temperature, humidity);

        if (result == 0) {
            Serial.print("Temperature: ");
            Serial.print(temperature);
            Serial.print(" °C\tHumidity: ");
            Serial.print(humidity);
            Serial.println(" %");

            if (isValidDHT11Reading(temperature, humidity)) {
                bool ok = sendToThingSpeak(temperature, humidity);
                if (!ok) {
                    // Retry sooner (30s) instead of waiting another 15 minutes
                    lastUploadAttempt = millis() - (UPLOAD_INTERVAL_MS - RETRY_INTERVAL_MS);
                }
            } else {
                Serial.println("Ignored out-of-range DHT11 reading.");
                lastUploadAttempt = millis() - (UPLOAD_INTERVAL_MS - RETRY_INTERVAL_MS);
            }
        } else {
            Serial.print("DHT11 error: ");
            Serial.println(DHT11::getErrorString(result));
            lastUploadAttempt = millis() - (UPLOAD_INTERVAL_MS - RETRY_INTERVAL_MS);
        }
    }

    yield(); // Let ESP8266 background tasks run smoothly
}
