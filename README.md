<div align="center">

# 🌡️ ESP8266 DHT11 Weather Monitor & Local Web Dashboard

**Smart IoT environmental monitor with ThingSpeak cloud logging, dual-Wi-Fi failover, persistent EEPROM settings, and a built-in dark-mode debug & configuration web portal.**

[![Platform](https://img.shields.io/badge/Platform-ESP8266%20%2F%20NodeMCU-blue.svg?style=for-the-badge&logo=espressif)](https://www.espressif.com/) [![Sensor](https://img.shields.io/badge/Sensor-DHT11-green.svg?style=for-the-badge)](https://www.arduino.cc/reference/en/libraries/dht11/) [![Cloud](https://img.shields.io/badge/Cloud-ThingSpeak%20REST%20API-orange.svg?style=for-the-badge)](https://thingspeak.com/) [![Web UI](https://img.shields.io/badge/Web%20UI-SoftAP%20%2B%20STA%20Dashboard-7cc4fa.svg?style=for-the-badge)](#%EF%B8%8F-built-in-web-dashboard--softap-portal) [![IDE](https://img.shields.io/badge/IDE-Arduino%20IDE-00979D.svg?style=for-the-badge&logo=arduino)](https://www.arduino.cc/)

</div>

---

## 📖 Overview

Unlike basic ESP8266 sensor sketches that hardcode credentials and fail silently when Wi-Fi drops, this firmware operates in simultaneous **`WIFI_AP_STA`** mode. It reads ambient temperature and relative humidity from a **DHT11** sensor, validates the readings against physical bounds, pushes telemetry to **ThingSpeak** over HTTP, and hosts a **live dark-mode web dashboard** (`ESP8266-Weather-Debug` at `http://192.168.4.1`) so you can inspect telemetry, trigger manual uploads, and reconfigure Wi-Fi credentials or GPIO pins on the fly without reflashing.

---

## ✨ Key Features

* **🌐 Built-in Dark-Mode Debug & Config Web UI:**
  * Accessible anytime via the device's own Wi-Fi Access Point (`ESP8266-Weather-Debug` at `http://192.168.4.1`) or its local STA IP address.
  * Displays live uptime, AP/STA connection status, temperature, humidity, sensor health/error strings, last HTTP status code, and time since last upload.
  * Includes a **Read & Send Now** button (`POST /force-send`) for instant testing and a smart **2-second auto-refresh toggle** that automatically pauses while you are typing into an input field.
* **💾 Persistent EEPROM Configuration (`ConfigData`):**
  * Store and update **Primary Wi-Fi**, **Secondary Wi-Fi**, and the **DHT11 GPIO Pin** directly from your browser—validated via a `0xD11E8266` magic header and saved across reboots.
* **📶 Dual-Wi-Fi Failover & Auto-Reconnect:**
  * Automatically attempts to connect to your primary Wi-Fi network and seamlessly falls back to a secondary network (e.g., a mobile hotspot) if the primary goes offline.
* **🛡️ Sanity-Checked Sensor Readings & Smart Retries:**
  * Filters out corrupted/out-of-range DHT11 spikes (accepting only $-10^\circ\text{C} \le T \le 60^\circ\text{C}$ and $5\% \le H \le 98\%$) and logs descriptive `DHT11::getErrorString()` messages.
  * Uploads immediately on boot (`firstRun`), then every **15 minutes** (`900,000 ms`), automatically falling back to a **30-second retry interval** (`30,000 ms`) if a sensor read or HTTP request fails.

---

## 🛠️ Hardware Requirements

| Component | Quantity | Notes |
| :--- | :---: | :--- |
| **ESP8266 Board** | 1 | NodeMCU v1.0 (ESP-12E), Wemos D1 Mini, or any ESP8266 module |
| **DHT11 Sensor** | 1 | 3-pin breakout module (recommended) or bare 4-pin sensor |
| **Jumper Wires** | 3 | Female-to-Female |
| **Micro-USB Cable** | 1 | Data-capable cable for flashing and $5\text{V}$ power |

---

## 🔌 Default Wiring & Pinout

By default, the firmware initializes the DHT11 on **`GPIO 2` (`D4` on NodeMCU)**, though you can reassign any pin between `GPIO 0` and `GPIO 16` live from the web dashboard without recompiling.

| DHT11 Pin | NodeMCU (ESP8266) Pin | GPIO | Notes |
| :--- | :--- | :--- | :--- |
| **VCC / `+`** | `3V3` | — | $3.3\text{V}$ Power |
| **DATA / `OUT`** | `D4` *(Default)* | `GPIO 2` | Configurable via Web UI (`0`–`16`) |
| **GND / `-`** | `GND` | — | Common Ground |

> **💡 Tip:** If using a bare 4-pin DHT11 instead of a 3-pin module, add a **$4.7\text{ k}\Omega$ to $10\text{ k}\Omega$ pull-up resistor** between `VCC` and `DATA`.

---

## ☁️ ThingSpeak Setup

1. Sign in to [ThingSpeak.com](https://thingspeak.com/) and create a **New Channel**.
2. Enable two fields in your channel settings:
   * **Field 1:** `Temperature (°C)`
   * **Field 2:** `Humidity (%)`
3. Save the channel, open the **API Keys** tab, and copy your **Write API Key**.

---

## 💻 Software & Installation

### 1. Prerequisites & Libraries

In the **Arduino IDE**:

1. Install the **ESP8266** board package via **Tools > Board > Boards Manager** (`http://arduino.esp8266.com/stable/package_esp8266com_index.json`).
2. Open **Sketch > Include Library > Manage Libraries...** and install:
   * **`DHT11`** by *Dhruba Saha* *(uses `dht11->readTemperatureHumidity()` and `DHT11::getErrorString()`)*
   * *(Built-in ESP8266 core libraries used: `ESP8266WiFi`, `ESP8266HTTPClient`, `ESP8266WebServer`, `EEPROM`)*

### 2. Configure & Flash

1. Clone this repository:

   ```bash
   git clone https://github.com/not-Raid/DHT-11-Temp-humidity-monitor-ESP8266-thingspeak-.git
   cd DHT-11-Temp-humidity-monitor-ESP8266-thingspeak-
   ```
2. Open the `.ino` sketch in the Arduino IDE and set your initial defaults at the top of the file:

   ```cpp
   // Default WiFi Credentials (editable later via Web UI)
   const char* DEFAULT_SSID_PRIMARY       = "YOUR_PRIMARY_SSID";
   const char* DEFAULT_PASSWORD_PRIMARY   = "YOUR_PRIMARY_PASSWORD";
   const char* DEFAULT_SSID_SECONDARY     = "YOUR_SECONDARY_SSID";
   const char* DEFAULT_PASSWORD_SECONDARY = "YOUR_SECONDARY_PASSWORD";
   
   // ThingSpeak Write API Key
   const char* apiKey = "YOUR_THINGSPEAK_WRITE_API_KEY";
   
   // Local Broadcast Access Point
   const char* AP_SSID = "ESP8266-Weather-Debug";
   const char* AP_PASS = "12345678"; // Set to "" for an open AP
   ```
3. Select your ESP8266 board (e.g., **NodeMCU 1.0 (ESP-12E Module)**), choose the COM port, and click **Upload**.

---

## 🖥️ Built-in Web Dashboard & SoftAP Portal

Once powered on, the ESP8266 immediately broadcasts its own configuration hotspot:

* **SSID:** `ESP8266-Weather-Debug`
* **Password:** `12345678`
* **Dashboard URL:** [`http://192.168.4.1`](http://192.168.4.1) *(also reachable via its assigned STA IP on your home router)*

### Web Endpoints

| Route | Method | Description |
| :--- | :---: | :--- |
| `/` | `GET` | Renders the live telemetry & EEPROM configuration dashboard |
| `/save` | `POST` | Saves primary/secondary Wi-Fi credentials and DHT11 GPIO pin to EEPROM and reconnects |
| `/force-send` | `POST` | Immediately reads the DHT11 sensor and pushes the values to ThingSpeak |

---

## ⏱️ Timing & Telemetry Behavior

| Parameter | Default Value | Behavior |
| :--- | :--- | :--- |
| **Boot Measurement** | Immediate (`firstRun`) | Reads and uploads right after startup |
| **Normal Upload Interval** | `15 minutes` (`900,000 ms`) | Periodic steady-state ThingSpeak logging |
| **Failure Retry Interval** | `30 seconds` (`30,000 ms`) | Fast retry if sensor read or HTTP `GET` fails |
| **HTTP Timeout** | `10 seconds` (`10,000 ms`) | Prevents blocking the web server on slow networks |
| **Valid Temp Range** | $-10^\circ\text{C}$ to $60^\circ\text{C}$ | Out-of-range readings are rejected before upload |
| **Valid Humidity Range** | $5\%$ to $98\%$ | Out-of-range readings are rejected before upload |

---

## 🔧 Serial Monitor Output (`115200` baud)

```text
AP Broadcasting: ESP8266-Weather-Debug | AP IP: 192.168.4.1
Local debug server started at http://192.168.4.1
Connecting to WiFi: MyHomeWiFi
....
Connected to primary WiFi. STA IP: 192.168.1.105
Temperature: 25 °C	Humidity: 58 %
ThingSpeak HTTP Response: 200
```

---

## 🤝 Contributing

Contributions, issues, and feature requests are always welcome! Feel free to open an issue or submit a pull request.

---
