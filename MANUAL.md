# Complete Setup Manual
**Edge-AI Based Vehicle Cabin Safety Monitoring System** (ESP32-S3)

Read this once from top to bottom, then follow the steps in order. Every step says what to do and
what you should see.

---
## 0. What you get and how it works (2-minute overview)

Every second the device checks the car:
1. **Door closed and ignition off?** If not, the car is "in use" → green LED, nothing else happens.
2. If yes (car locked and unattended) it reads temperature, humidity, CO₂, PIR and radar. If something may be inside it also takes a tiny camera picture (only brightness/motion numbers are kept; **no pictures are stored**).
3. **Layer 1 – rules** (easy to explain): occupant + cabin ≥ 30 °C → CAUTION, ≥ 35 °C → WARNING, ≥ 40 °C → HAZARD; CO₂ ≥ 2500 / 5000 ppm also raise the level; two sensors agreeing raise it one more level.
4. **Layer 2 – AI**: a tiny INT8 neural network (10 inputs → 16 → 8 → 4 outputs) also estimates the risk, including how long the car has been locked.
5. **Arbiter**: final risk = never lower than the rules; the AI may raise it by at most one level.
6. HAZARD seen 2 cycles in a row → **buzzer + red LED** (≈ 2 s after the hazard starts), event written to the SD card, optional phone notification.
7. The alarm stops when the door is opened / ignition turned on / the cabin is safe again. The **BOOT button** silences the siren for 60 s (it then returns if the hazard is still there). Pressing it when only the AI (not the rules) caused the alarm tells the device "false alarm" and it becomes slightly less eager (bounded, rate-limited – FYP-II adaptive layer).

LED / buzzer meaning:

| Indicator | Meaning |
|---|---|
| Green steady | car in use |
| Green short blink every 2 s | car locked, monitoring, all fine |
| Amber (red+green) steady | occupant inside, cabin getting warm |
| Red blinking + loud beeping | **HAZARD ALARM** |
| Red steady, no sound | alarm silenced by button (returns after 60 s) |
| Red slow blink + chirp every 5 s | **FAULT** – self-test failed, press RESET after fixing |

---
## 1. Shopping list
Exactly the parts of your proposal's budget (page 22): ESP32-S3 DevKitC-1 N16R8, RD-03D radar, SCD41, SHT31, AM312, OV5640 (DVP module), KY-005, PC817 4-channel board, buzzer + RGB module, microSD module + card, buck converter, battery pack, USB-C module, wires, perfboard, enclosure, protection parts.
Additionally useful: a **2N2222/BC547 transistor + 1 kΩ + 100 Ω resistors** (for the IR LED), **220 Ω resistors** (for the LEDs), a USB data cable, a multimeter. The relay module of the budget is not used by this firmware.

## 2. Install the software (once)
1. Install **Visual Studio Code**: https://code.visualstudio.com
2. In VS Code open *Extensions* (Ctrl+Shift+X), search **PlatformIO IDE**, click *Install*. Wait until it finishes (several minutes) and restart VS Code when asked.
3. *(optional, for the AI training and the PC tests)* Install **Python 3.9+** and, on Linux/Mac/WSL, `g++` and `make`.

## 3. Open the project
1. Unzip `cabin-safety-monitor.zip` to a folder **without spaces or special characters**, e.g. `C:\fyp\cabin-safety-monitor`.
2. VS Code → *File → Open Folder…* → choose that folder. PlatformIO detects `platformio.ini` and downloads the ESP32 platform (Arduino core 2.0.14, ~1 GB, needs internet **once**). Wait until the status bar shows no activity.

## 4. (Optional but recommended) Run the PC tests
Proves the logic on your computer before touching hardware.
```
cd test/host
make test
```
You should see `ALL TESTS PASSED` (542,590 unit checks + 17 simulated car scenarios). On Windows use WSL or MSYS2 (`g++`, `make`).

## 5. (Optional) Re-train the AI model
A trained model is already included (`lib/cabin_core/src/model_data.h`). To retrain:
```
cd ml
pip install -r requirements.txt
python train_model.py            # prints accuracy, rewrites model_data.h + test vectors
cd ../test/host && make test     # re-verify C++ == Python
```
Important: the training data are **synthetic** (computer generated parked-car situations). For the final FYP-II report collect real logs and extend `make_dataset()` / add your own CSV so the model learns from real measurements. If you change the feature formulas, change both `ml/train_model.py` and `lib/cabin_core/src/feature_extract.cpp`.

## 6. Build the hardware – step by step (bring-up order)
Follow `hardware/WIRING.md` for every wire. **Do not wire everything at once**: add one module, test it, then add the next. A good temporary firmware option is `SELFTEST_STRICT 0` in `include/config.h` (the system then runs with missing modules and only prints warnings). Set it back to `1` at the end.

Order:
1. ESP32-S3 alone on USB → flash the project (Step 7) → serial monitor shows `SELF-TEST FAILED: SHT31 …` (expected, nothing connected yet).
2. Add **SHT31** (GPIO1/2). Self-test line `SHT31 … OK`.
3. Add **SCD41** to the same two I2C wires. `SCD41 CO2 … OK`.
4. Add **RGB LED + buzzer** (self-test plays one beep + LED flash).
5. Add **PIR** (GPIO21), then **radar** (GPIO47, 5 V!). `RD-03D radar … OK`.
6. Add **microSD** (format the card as **FAT32**). `microSD card … OK`.
7. Add **camera** (+ IR transistor circuit). `OV5640 camera … OK`.
8. Add the **PC817 board** (or just use two jumper wires to GND for the bench, see WIRING.md §5).

## 7. Build and upload
1. Connect the board with a USB-C **data** cable to the port marked **UART** (the one with the USB-serial chip).
2. Click the **PlatformIO icon** (alien head) → *PROJECT TASKS → esp32s3 → General → Upload* (or the → arrow in the bottom bar).
3. If it says *"Failed to connect"*: hold the **BOOT** button, tap **RESET (EN)**, release BOOT, upload again. If it still fails, unplug the wires on GPIO45/46 (strapping pins) and retry.
4. Open the serial monitor (plug icon in the bottom bar, speed 115200).

Expected output on a fully wired device:
```
=== Edge-AI Cabin Safety Monitor ===
---- SELF-TEST ----
SHT31 temp/humidity : OK
SCD41 CO2           : OK
RD-03D radar        : OK
OV5640 camera       : OK
microSD card        : OK
PIR / buzzer / LEDs : cannot be self-checked (you should have heard a beep)
Self-test passed. Monitoring started.
```
Then a CSV status line every 5 s while locked (every 60 s while "in use").

## 8. Bench test (no car needed)
Use the jumper-wire door/ignition simulation (WIRING.md §5). **Never use a child or animal for tests – use yourself, a warm water bottle or a dummy.**
1. *Car in use*: GPIO39 connected to GND (door open) → green LED steady.
2. Remove the jumper (door closed, ignition off) → green short blinks = monitoring.
3. *Occupant*: move in front of the radar/PIR → amber appears once the cabin is ≥ 30 °C; at room temperature the system correctly stays green (cool cabin = no danger).
4. *Hazard*: warm the SHT31 gently to > 40 °C with a **hair dryer from ≥ 20 cm** (do not overheat; sensor limit 125 °C, plastic parts melt earlier) while you move in front of the sensors. After ~2 s: **red + beeping**.
5. Press the **BOOT button**: siren stops, red steady; after 60 s it returns if still hot.
6. Connect GPIO39 to GND (door open): alarm ends, green steady.
7. Remove the SD card and read it on a PC: `cabin_log.csv` and `events.csv` (events contain `BOOT_OK`, `ALARM_START`, `BUTTON_PRESSED`, `ALARM_END`).
8. Fault test: unplug the SHT31 and press RESET: red slow blink + chirps = FAULT mode works.

## 9. Install in the car
1. Mount the enclosure on the dashboard / headliner area with a **clear view of the rear seat** (radar and PIR face the seats, camera sees the back seat).
2. Power: fused (2 A) battery pack → buck 5 V (WIRING.md §1). Charge via the USB-C module. Estimate battery life by measuring the current with a multimeter – the board never sleeps.
3. Door / ignition: connect through the PC817 board as in WIRING.md §4. Verify with the serial monitor that opening the door changes the printed `door_closed` column to 0 and turning the ignition to ACC sets `ignition_on` to 1. If reversed, change `DOOR_OPEN_WHEN_LOW` / `IGNITION_ON_WHEN_LOW`.
4. Keep the SCD41 away from direct sun and the dashboard heat source (reads high otherwise), and keep the SHT31 in airflow but shaded.
5. Set `SELFTEST_STRICT` back to `1` and upload the final firmware.

## 10. Optional: phone notification over Wi-Fi
1. Phone: install the free **ntfy** app and subscribe to a long random topic, e.g. `cabin-alert-8f3k29xq`.
2. Edit `include/secrets.h`: your Wi-Fi name, password and `https://ntfy.sh/<your-topic>`.
3. In `include/config.h` set `#define WIFI_ENABLED 1`. Upload again.
4. On every alarm the device connects in a **background task**, sends one message and disconnects. The local alarm never waits for Wi-Fi (a car parked outside the router's range simply sends nothing). Note: Wi-Fi in a parked car normally means a phone hotspot or a nearby router.

## 11. Use the logs for the FYP-II evaluation
* `cabin_log.csv` columns: `t_ms, epoch, door_closed, ignition_on, unattended, temp_c, hum_pct, co2_ppm, co2_slope, pir, radar, radar_m, vis_valid, vis_motion, vis_bright, votes, rule, ai, final, ai_hazard_p, alarm, siren, reasons`.
* Summary: `python tools/analyze_log.py cabin_log.csv events.csv --occupied START_MS END_MS` (give the time ranges when a dummy/heated bottle really was inside) → recall, false alarms, alarm periods.
* Baselines for your comparison: set `ai_valid` off (rules only) by building with the AI pointer `NULL` in `main.cpp`; single-sensor baselines can be computed offline from the log columns; frozen vs adaptive = adaptation on/off (`AdaptiveConfig::max_adaptations = 0`).
* The AI quantities (`ai`, `ai_hazard_p`) are logged even when they did not change the decision, so you can analyse them offline.
* Time stamps: `t_ms` is time since boot. `epoch` is real time only after one successful Wi-Fi/NTP sync (otherwise 0). Add a DS3231 RTC if you need real time without Wi-Fi.

## 12. Settings you may want to change
| Setting | File | Default |
|---|---|---|
| Temperature limits CAUTION/WARNING/HAZARD | `lib/cabin_core/src/rules.h` (`RuleConfig`) | 30 / 35 / 40 °C |
| CO₂ limits | same | 2500 / 5000 ppm |
| Debounce (cycles in a row before alarm) | `cabin_monitor.h` (`confirm_cycles`) | 2 |
| Silence time | `cabin_monitor.h` (`silence_ms`) | 60 s |
| Pins, polarity, timing, strict self-test, Wi-Fi | `include/config.h` | see file |
If you change limits, a few unit tests that check these exact numbers will fail – adjust them in `test/host/test_core.cpp`, then `make test`.

## 13. Troubleshooting
| Symptom | Cause / fix |
|---|---|
| Upload: "Failed to connect" | USB data cable, use the **UART** port; hold BOOT + tap RESET; unplug GPIO45/46 wires |
| No serial text | Monitor speed 115200; correct COM port; press RESET |
| `SHT31 not answering` | SDA = GPIO1, SCL = GPIO2, 3V3, GND; breakout needs pull-ups (most have) |
| `SCD41 not answering` | 3.3 V version only; same I2C wires; give it 1 s after power-up |
| `radar sends no data` | radar powered by **5 V**, radar **TX → GPIO47**, common GND; set `DEBUG_RADAR_RAW 1` to see bytes (frames start `AA FF 03 00`, end `55 CC`) |
| Radar bytes appear but presence never detected | RD-03D reports **moving** targets; a perfectly still object may vanish. Layout differs → compare with `rd03d.h` comment |
| `camera init failed` | check every camera pin against WIRING.md; ribbon seated and locked; module power 3.3 V; try a shorter ribbon |
| Camera works but picture always dark | fit an IR-cut-free camera + stronger IR LED; the numbers only need brightness/motion |
| `microSD card not found` | FAT32, ≤ 32 GB card, CS = GPIO46, power pin matches module (5 V vs 3.3 V) |
| Random resets | power: buck converter 5 V ≥ 2 A, bulk capacitor 470 µF near the board, separate 3.3 V for camera/SD |
| Alarm in an empty car | check PIR (moving air / sun), radar range (`RADAR_MAX_RANGE_M`), CO₂ near 5000 ppm sensor placement |
| No alarm although hot and occupied | check the serial line: `votes` must be ≥ 1 (a still sleeping child may be seen only by the radar), `door_closed`=1 and `ignition_on`=0, `final` must reach HAZARD |
| Notification never arrives | `WIFI_ENABLED 1`, SSID/password, 2.4 GHz network, topic name identical in app and URL |

## 14. Honest limits (please read – also for your report)
* **Tested vs untested.** The logic and the real firmware code were tested on a PC (see `docs/TEST_REPORT.md`). The build sandbox had no internet, so the firmware could **not be compiled with the real ESP32 toolchain nor run on real hardware** here. Only standard Arduino-ESP32 2.0.14 APIs are used and versions are pinned, so problems should be small (e.g. a pin or a library signature) – if PlatformIO shows a compile error, copy it and it can be fixed quickly.
* **AI runtime.** The proposal names TensorFlow Lite Micro. This project implements the same idea (post-training INT8 quantised network, integer inference, < 1 KB) with a small own C++ runtime (`nn_int8.cpp`), because it is dependency-free, bit-exactly verified against the Python reference and easy to explain. To switch to TFLM later, replace `AiModel::forward()`; everything else stays the same.
* **Camera.** The camera produces brightness and motion numbers only. Classification "person / pet / empty" from the picture (mentioned in the proposal) needs an image model and a labelled data set – a natural FYP-II extension.
* **Radar.** The RD-03D is documented as a moving-target radar; whether it reliably sees a breathing, motionless baby must be **measured by you** (that is exactly research question 1). The design lets CO₂ rise and the camera/PIR fill that gap, and the rule layer raises an alarm on temperature + any single presence vote.
* **Data.** The AI model is trained on synthetic data; its accuracy (93 %) says nothing about real cars until retrained with real logs. Thresholds (30/35/40 °C) are engineering defaults to be validated.
* **Safety.** This is a research prototype, not a certified safety product. Never rely on it as the only protection for a child or pet; never leave them alone in a car.
