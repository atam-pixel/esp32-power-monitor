# ESP32 Power and Temperature Monitor

A battery load monitor built on an ESP32 that measures **voltage, current and temperature** in real time, logs the data to a laptop and turns it into plots. Built over winter break 2026 by Atam Bains-Khatra (2nd-year Electrical and Computer Engineering, University of Windsor).

**🎥 Demo video (90 s):** [Watch on YouTube](https://youtu.be/otpuPZmPyYg)

![Monitor running next to a multimeter: the meter reads 4.80 V and the ESP32 reads 4.735 V](docs/setup_meter.jpg)

## Results at a glance

| Measurement | Result |
|---|---|
| Voltage accuracy vs multimeter | within about 1.5% (4.735 V vs 4.80 V) |
| Current accuracy vs multimeter (after calibration) | under 1% (0.233 A vs 0.235 A) |
| Current error found before calibration | 27% high (0.298 A vs 0.235 A) |
| 60-minute load test | 4.99 V → 4.75 V, 0.232 A → 0.220 A |
| Energy and charge delivered in 60 min | 1.09 Wh, 225 mAh |
| Load resistor temperature | 25.1 °C → 34.9 °C, levelling off after about 25 min |

## 60-minute load test

![60-minute load test: voltage, current and load temperature over time](docs/discharge_plot.png)

- **Voltage** drops quickly at first and then more slowly, the normal discharge curve for NiMH cells under load.
- **Current** falls with voltage, as Ohm's law predicts: V ÷ I stayed at about 21.5 Ω the whole test. The staircase shape comes from printing current to 1 mA resolution, not from the sensor.
- **Temperature** rises fast and then flattens at about 35 °C, where the resistor sheds heat as fast as it makes it (thermal steady state).

## Live web page

The ESP32 joins Wi-Fi and serves a page that refreshes every 2 seconds, so you can watch voltage, current, temperature and power from a phone on the same network. As a check, 4.834 V ÷ 0.218 A ≈ 22 Ω, matching the load resistance measured with a multimeter.

![Live web page on a phone: 4.834 V, 0.218 A, 18.62 °C, 1.056 W](docs/web_page.png)

## How it works

![Wiring diagram](docs/wiring.svg)

1. Current flows from the battery through the INA226's 0.1 Ω shunt resistor into a 20 Ω load (two 10 Ω, 10 W resistors in series).
2. The **INA226** measures the bus voltage and the tiny voltage across its shunt, and the ESP32 reads both over **I2C**.
3. A **DS18B20** probe taped to the load resistor reports its temperature over **1-Wire** (with a 4.7 kΩ pull-up).
4. The firmware runs two **FreeRTOS** tasks:
   - `read_task` reads both sensors about every 1.8 s and puts a reading on a queue.
   - `print_task` waits on the queue and prints each reading over USB serial.

   The queue means the print task always gets a complete, matching set of values. Two tasks sharing one global variable could read it half-updated (a race condition).
5. A **Python** script on the laptop (`tools/logger.py`) listens on the serial port and saves every reading to CSV. `tools/plot.py` turns the CSV into the plots above and calculates energy and charge delivered.

## Calibration: finding a 27% error

At first the INA226 reported **0.298 A**. Ohm's law with my measured load resistance (about 21.1 Ω after subtracting probe resistance) predicted only about 0.24 A. To settle it, I put my multimeter **in series** with the load and measured **0.235 A** directly, so the sensor was reading about 27% high.

The INA226 calculates current as `shunt voltage ÷ shunt resistance`. The board's shunt is marked 0.100 Ω, but the effective resistance on that path (resistor tolerance plus breadboard contacts) was higher. I calculated the effective value from the measured current:

```
0.0298 V ÷ 0.235 A ≈ 0.127 Ω
```

After updating `SHUNT_OHMS` to 0.127 in the firmware, the ESP32 read **0.233 A** against the meter's **0.235 A**, under 1% error.

## Hardware

| Part | Purpose |
|---|---|
| Freenove ESP32-WROVER + GPIO extension board | Microcontroller (ESP-IDF v6.1, FreeRTOS) |
| INA226 module (HW-899, 0.1 Ω shunt, address 0x40) | Voltage and current sensing over I2C |
| DS18B20 waterproof probe + 4.7 kΩ resistor | Load temperature over 1-Wire |
| 2 × 10 Ω 10 W resistors in series | 20 Ω load |
| 4 × AA NiMH (2 × 2-cell holders in series) | About 5 V source |
| Digital multimeter | Checking and calibrating the readings |

## Pin connections

| ESP32 | Connects to |
|---|---|
| 3.3V | INA226 VCC, DS18B20 red, 4.7 kΩ pull-up |
| GND | INA226 GND, DS18B20 black, battery −, load end |
| GPIO 32 | INA226 SDA |
| GPIO 33 | INA226 SCL |
| GPIO 13 | DS18B20 yellow (data) |

GPIO 21 and 22 are used by the camera on this board, GPIO 2, 14 and 15 by the SD card, and GPIO 12 is a boot strapping pin, so I2C and 1-Wire use 32, 33 and 13.

## Build and run

Firmware (ESP-IDF v6.1):

```bash
cd esp32-power-monitor
idf.py build flash monitor
```

The DS18B20 driver comes from the ESP Component Registry (`espressif/ds18b20`) and downloads on the first build.

Logging and plotting (Python 3, on the laptop, with the serial monitor closed):

```bash
python3 -m pip install pyserial pandas matplotlib
cd tools
python3 logger.py        # Ctrl+C to stop; saves discharge.csv
python3 plot.py          # saves discharge_plot.png
```

For the Wi-Fi web page, create `main/wifi_secrets.h` with your network details (this file is in `.gitignore`, so it never goes to GitHub):

```c
#define WIFI_SSID "your wifi name"
#define WIFI_PASS "your wifi password"
```

The ESP32 prints its address on the serial monitor at startup. Open it in a browser on the same network (2.4 GHz Wi-Fi only).

Set `PORT` in `tools/logger.py` to your board's serial port (`ls /dev/cu.*` on macOS).

## What I learned

- Reading sensor registers over I2C with the ESP-IDF master driver, and joining two bytes into one 16-bit value
- Structuring firmware with FreeRTOS tasks, queues and priorities
- Why 1-Wire needs a pull-up resistor (open-drain bus)
- Never trusting one instrument: checking the sensor against a meter in series exposed a 27% error
- Logging serial data to CSV and analysing it with pandas and matplotlib

## Next steps

- Print current to 0.1 mA so the current plot is smooth
- Run a full discharge test to the cells' cutoff voltage
- Move the circuit from breadboard to a custom PCB
