# Edge-AI Based Vehicle Cabin Safety Monitoring System – Firmware, AI model and tests

ESP32-S3 firmware that watches a parked, locked car and sounds a local alarm within 5 seconds when a
child/pet/person is inside and the cabin becomes dangerous. It works **fully offline**; Wi-Fi
notification is optional.

**Start here → [`MANUAL.md`](MANUAL.md)** (complete step-by-step guide, step 1 to the last step).
Wiring → [`hardware/WIRING.md`](hardware/WIRING.md). What was tested → [`docs/TEST_REPORT.md`](docs/TEST_REPORT.md).

```
platformio.ini            build settings (ESP32-S3-DevKitC-1 N16R8)
include/config.h          ALL pins / timings / options          <- edit here
include/secrets.h         Wi-Fi name, password, notification URL (optional)
src/main.cpp              main program = the flow chart of the proposal
src/hal/                  drivers: sensors, radar, camera, SD, alarm, Wi-Fi, flash
lib/cabin_core/src/       the "brain" (pure C++, tested on a PC):
                            rules.*      fixed rule-based safety floor
                            nn_int8.*    on-device INT8 neural network (+ model_data.h)
                            arbiter.*    AI can never go below the rules
                            cabin_monitor.*   state machine, alarm latch, silence button
                            adaptive.*   bounded, rate-limited adaptation (FYP-II)
ml/train_model.py         trains + quantises the model, writes model_data.h
test/host/                automated tests (make test)
tools/analyze_log.py      evaluation helper for the SD-card logs
```

Run all automated tests on your PC (needs `g++` and `make`):
```
cd test/host
make test
```
