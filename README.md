<div align="center">

# 🌡️ ESP8266 DHT11 Temperature & Humidity Monitor (ThingSpeak IoT)

**Real-time environmental monitoring powered by the ESP8266 microcontroller, DHT11 sensor, and the ThingSpeak IoT Cloud platform.**

[![Platform](https://img.shields.io/badge/Platform-ESP8266%20%2F%20NodeMCU-blue.svg?style=for-the-badge&logo=espressif)](https://www.espressif.com/) [![Sensor](https://img.shields.io/badge/Sensor-DHT11-green.svg?style=for-the-badge)](https://www.adafruit.com/product/386) [![Cloud](https://img.shields.io/badge/Cloud-ThingSpeak-orange.svg?style=for-the-badge)](https://thingspeak.com/) [![IDE](https://img.shields.io/badge/IDE-Arduino%20IDE-00979D.svg?style=for-the-badge&logo=arduino)](https://www.arduino.cc/) [![License](https://img.shields.io/badge/License-MIT-lightgrey.svg?style=for-the-badge)](LICENSE)

</div>

---

## 📖 Overview

This project turns an **ESP8266** (such as a NodeMCU v1.0 or Wemos D1 Mini) and a **DHT11** digital sensor into a smart, Wi-Fi-enabled weather and environmental station. It periodically reads ambient temperature and relative humidity data and transmits those readings directly to a **ThingSpeak** channel over HTTP/HTTPS for live visualization, historical logging, and remote access from anywhere in the world.

---

## ✨ Features

* **Real-Time Telemetry:** Continuously captures temperature ($^\circ\text{C}$ / $^\circ\text{F}$) and relative humidity ($\%$).
* **Cloud Visualization:** Automatically logs data to ThingSpeak to generate live, interactive charts and gauges.
* **Low-Cost & Compact:** Built using widely available, beginner-friendly hardware components.
* **Auto-Reconnect Logic:** Handles Wi-Fi drops gracefully and resumes uploading once connectivity is restored.
* **Customizable Sampling Rate:** Easily adjust the upload interval to balance real-time responsiveness and ThingSpeak's free-tier rate limits ($\ge 15\text{ seconds}$).

---

## 🛠️ Hardware Requirements

| Component | Quantity | Notes |
| :--- | :---: | :--- |
| **ESP8266 Board** | 1 | NodeMCU v1.0 (ESP-12E) or Wemos D1 Mini recommended |
| **DHT11 Sensor** | 1 | 3-pin module (with built-in pull-up resistor) or bare 4-pin sensor |
| **Jumper Wires** | 3 | Female-to-Female (for NodeMCU header pins) |
| **Breadboard** | 1 | *Optional*, helpful for prototyping |
| **Micro-USB Cable** | 1 | Data-capable cable for flashing firmware and powering the board |

---

## 🔌 Circuit & Pinout Wiring

Connect the DHT11 sensor module to your ESP8266 board according to the table below:

| DHT11 Pin | NodeMCU (ESP8266) Pin | Description |
| :--- | :--- | :--- |
| **VCC / `+`** | `3V3` | $3.3\text{V}$ Power Supply |
| **DATA / `OUT`** | `D4` *(GPIO 2)* | Digital Signal Pin *(Update in code if using another GPIO)* |
| **GND / `-`** | `GND` | Common Ground |

> **💡 Tip:** If you are using a raw 4-pin DHT11 sensor instead of a 3-pin breakout module, place a **$4.7\text{ k}\Omega$ to $10\text{ k}\Omega$ pull-up resistor** between the `VCC` and `DATA` pins.

---

## ☁️ ThingSpeak Setup

Before uploading the code to your ESP8266, configure your cloud channel:

1. **Create an Account:** Sign up or log in at [ThingSpeak.com](https://thingspeak.com/).
2. **Create a New Channel:**
   * Navigate to **Channels > My Channels > New Channel**.
   * Enter a **Name** (e.g., *Room Environment Monitor*).
   * Enable **Field 1** and label it `Temperature (°C)`.
   * Enable **Field 2** and label it `Humidity (%)`.
   * Click **Save Channel**.
3. **Retrieve Your API Key:**
   * Go to the **API Keys** tab inside your newly created channel.
   * Copy the **Write API Key** (and note your **Channel ID** if using the official ThingSpeak library).

---

## 💻 Software & Installation

### 1. Prerequisites

* Download and install the [Arduino IDE](https://www.arduino.cc/en/software).
* Add ESP8266 board support in Arduino IDE:
  1. Open **File > Preferences**.
  2. Add `http://arduino.esp8266.com/stable/package_esp8266com_index.json` to **Additional Boards Manager URLs**.
  3. Open **Tools > Board > Boards Manager**, search for `esp8266`, and click **Install**.

### 2. Required Libraries

Open **Sketch > Include Library > Manage Libraries...** in the Arduino IDE and install:

* **DHT sensor library** by *Adafruit*
* **Adafruit Unified Sensor** by *Adafruit*
* **ThingSpeak** by *MathWorks* *(if using the official ThingSpeak SDK)*

### 3. Configuration & Flashing

1. Clone this repository:

   ```bash
   git clone https://github.com/not-Raid/DHT-11-Temp-humidity-monitor-ESP8266-thingspeak-.git
   cd DHT-11-Temp-humidity-monitor-ESP8266-thingspeak-
   ```
2. Open the `.ino` sketch file in the Arduino IDE.
3. Update the configuration variables with your credentials:

   ```cpp
   const char* ssid = "YOUR_WIFI_SSID";
   const char* password = "YOUR_WIFI_PASSWORD";
   const char* apiKey = "YOUR_THINGSPEAK_WRITE_API_KEY";
   ```
4. Select your board under **Tools > Board > ESP8266 Boards** (e.g., *NodeMCU 1.0 (ESP-12E Module)*) and select the proper **Port**.
5. Click **Upload** (`Ctrl + U`) and open the **Serial Monitor** at `115200` baud to view live debug logs.

---

## 📊 Expected Output

Once connected to Wi-Fi, your Serial Monitor will display periodic readings similar to:

```text
Connecting to WiFi........
WiFi connected! IP address: 192.168.1.42
Temperature: 26.40 °C | Humidity: 61.00 %
Data sent to ThingSpeak successfully! (HTTP 200)
```

On your **ThingSpeak Channel Dashboard**, two real-time line graphs will begin plotting temperature and humidity updates every 15–20 seconds.

---

## 🔧 Troubleshooting

* **`Failed to read from DHT sensor!`:** Check your jumper wire connections, ensure the data pin in your code matches the physical pin (`D4` = `GPIO 2`), and verify that the sensor is receiving $3.3\text{V}$.
* **ThingSpeak Not Updating:** Ensure your delay interval between uploads is at least **15 seconds**, as ThingSpeak's free tier rejects faster consecutive writes. Double-check that you used the **Write API Key** and not the Read API Key.
* **Board Not Detected on COM Port:** Install the appropriate USB-to-Serial driver (**CH340** or **CP2102**) depending on your NodeMCU board variant.

---

## 🚀 Future Improvements

* \[ \] Add deep-sleep mode (`ESP.deepSleep()`) for battery-powered deployments.
* \[ \] Integrate an OLED display (`SSD1306`) for local, offline readings.
* \[ \] Upgrade to a **DHT22 (AM2302)** or **BME280** for higher accuracy and barometric pressure sensing.
* \[ \] Add email/webhook alerts via ThingSpeak React when temperature or humidity crosses a threshold.

---

## 🤝 Contributing

Contributions, issues, and feature requests are welcome! Feel free to fork this repository and submit a pull request.

---

## 📄 License

This project is open-source and available under the [MIT License](LICENSE).

---

<div align="center"> Made with ❤️ by <a href="https://github.com/not-Raid">not-Raid</a> </div>
