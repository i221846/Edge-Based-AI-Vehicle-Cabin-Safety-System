# Test Report (what was tested, how, and what was NOT)

All tests are automated: `cd test/host && make test` (needs only `g++` and `make`).

## A. Unit tests of the core logic (`test_core.cpp`) – 542,590 checks, 0 failed
Compiled with `-std=c++11 -Wall -Wextra -Werror` and run with AddressSanitizer + UBSan.
* CRC-8 against the official Sensirion example (0xBEEF → 0x92); SHT31 / SCD41 decoding; corrupted data rejected
* RD-03D frame parser: garbage before frame, byte-by-byte feeding, bad tail, empty frame, recovery
* Camera maths: brightness, brightness-independent motion, RGB565 conversion
* Feature extraction + INT8 quantisation (range, rounding, invalid sensors)
* **AI model: 200 test vectors produced by the Python trainer give the same outputs in C++**
* Rule layer (all levels, dead sensors, CO2-only case, combined votes)
* Arbiter, exhaustively for all 4×4×2 inputs: final ≥ rule level, AI adds at most one level
* Adaptive layer: step, rate limit, max magnitude, auto-reset + lock, invalid saved values
* Monitor: debounce, latch, silence + resume, door-open clears alarm, empty cabin never alarms,
  AI-driven alarm lowers bias but rule-driven alarm cannot be weakened
* Log formatting (header/column match, safe truncation)
* 200,000 random sensor snapshots: invariants always hold (final ≥ rule, no alarm while car in use)

## B. End-to-end tests of the real firmware on a simulated car (`test_sim_firmware.cpp`) – 17 scenarios, 0 failed
The unmodified `src/main.cpp` and `src/hal/*.cpp` run against a fake world (I2C devices that speak the
real SHT31/SCD41 protocol with CRC, radar byte stream, camera frames, SD card, Wi-Fi, flash, clock).
| Scenario | Result |
|---|---|
| Child in a heating car | alarm 2.0 s after the cabin reached the 40 °C hazard limit (requirement ≤ 5 s); never before the 35 °C warning limit; SD log + event + Wi-Fi notification created |
| Empty car heating to 55 °C for 30 min | no alarm |
| Door opened during alarm | alarm stops within 2 s |
| Silence button | siren off ~1 s after press, back after 60 s |
| Radar dies, PIR only | alarm still raised |
| SHT31 dies | SCD41 thermometer takes over, alarm still raised |
| Self-test: SHT31 / SCD41 / radar / camera / SD missing | system halts in FAULT mode, red LED blinks, watchdog still fed |
| Camera refuses grey-scale | falls back to RGB565; dark cabin switches IR on and off again |
| Camera motion | static scene score < 1, moving scene > 10 |
| Ignition on, hot, occupant | no alarm |
| SD card pulled and re-inserted | alarm unaffected, logging recovers by itself |
| Long exposure at 38 °C | AI raises WARNING→HAZARD after ~50 min; button press stores a lower bias in flash |
| Corrupted saved bias | ignored / reset, system works normally |
Main loop never blocked longer than 3 s (watchdog limit is 20 s). The firmware also compiles with
`WIFI_ENABLED=0` and `SELFTEST_STRICT=0` with `-Wall -Wextra -Werror`.

## C. AI model (synthetic data)
INT8 accuracy 93 % on unseen *synthetic* data (HAZARD recall 96 %, SAFE 97 %). The data are computer-made;
retrain with real logs before claiming real-world performance.

## D. NOT tested here (cannot be tested without the physical board) – you must verify on hardware
1. Compilation with the real ESP32 toolchain (PlatformIO could not be installed in the build sandbox – no internet).
   The code uses only standard Arduino-ESP32 2.0.14 APIs (pinned in `platformio.ini`); if PlatformIO reports a
   compile error, send it and it is a one-line fix.
2. Electrical wiring, power, camera pin order, real sensor timing, real RD-03D byte layout (enable `DEBUG_RADAR_RAW`).
3. Real-car calibration of thresholds.
