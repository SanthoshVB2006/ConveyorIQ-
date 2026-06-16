# ConveyorIQ-
ConveyorIQ is a real time Industrial IoT platform for conveyor object tracking, precision counting, inventory auditing, and edge-based monitoring using ESP32 and MQTT.

# 🏭 ConveyorIQ | Real-Time Industrial Conveyor Monitoring System

ConveyorIQ is a standalone, industrial IoT edge node engineered to monitor high-speed conveyor systems in real-time. By combining sensor fusion, robust firmware architecture, and cloud telemetry, it delivers accurate object counts, data persistence across power cycles, and actionable insights for Industry 4.0 operations.

---

## 🚀 Key System Highlights

* **Sensor Fusion for High Reliability:** Combines complementary Photoelectric and Ultrasonic sensing methods to ensure high-accuracy identification.
* **Data Persistence (NVS):** Counts are written to Non-Volatile Storage (NVS) to prevent data loss during unexpected factory floor power failures.
* **Automated Time Synchronization:** Integrated NTP-based clock management provides automated daily resets and scheduled, consistent shift reporting.
* **Industrial Grade Diagnostics:** Built with fault tolerance, optimized for low power consumption, and engineered for continuous 24/7 standalone execution.

---

## 🛠️ Tech Stack & Key Specifications

### 💻 System Specifications
* **Microcontroller:** Dual-Core ESP32 ($240\text{ MHz}$) running **FreeRTOS** for deterministic task handling.
* **Firmware Environment:** Embedded C / FreeRTOS.
* **Network Connectivity:** Wi-Fi $802.11\text{ b/g/n}$ with **MQTT (QoS 1)** protocol execution.
* **Hardware Interface Layer:** * **Display:** Local OLED Data Panel (I2C interface topology).
  * **Sensors:** Photoelectric Proximity Switch + Ultrasonic Distance Profiling.
  * **Power Footprint:** $5\text{V DC}$ Supply.
  * **Operating Range:** $0^\circ\text{C}$ to $60^\circ\text{C}$.

### ☁️ Cloud & Analytics
* **Cloud Platform Core:** Adafruit IO data stream pipeline.
* **Web UI Dashboard:** Low-latency custom website tracking real-time shift counts, total runtime day metrics, and system connectivity diagnostics.

---

## 🔄 System Workflow Architecture

The edge firmware sequences data sequentially through a high-performance process pipeline:

```text
[ Sensor Array ] ---> [ Debounce Filtering ] ---> [ State Check Validation ]
                                                            |
[ NTP Daily Reset ] <--- [ Web Dashboard ] <--- [ MQTT Publish ] <--- [ NVS Cache ]
