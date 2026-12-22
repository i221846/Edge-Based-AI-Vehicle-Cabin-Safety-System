// =============================================================================
// config.h  -  ALL settings of the project in one place.

#pragma once // // to avoid a redefinition error.


// 1) PIN MAP  (ESP32-S3-DevKitC-1 N16R8)
//    GPIO 26-37 are used internally by flash/PSRAM and GPIO 19/20 by USB, GPIO 43/44
//    by the serial port - they are NOT used here. See hardware/WIRING.md.
// -----------------------------------------------------------------------------
#define PIN_I2C_SDA     1    // Carries data between ESP32 and SHT31/SCD41 sensors.
#define PIN_I2C_SCL     2    // Provides timing for communication with the sensors.
#define PIN_IGNITION    3    // Detects whether the vehicle ignition is ON or OFF.
#define PIN_LED_R      14    // Turns on the red light for an alarm or danger.
#define PIN_PIR        21    // Detects movement using body heat.
#define PIN_IR_ILLUM   38    // Controls the IR light to help the camera see in darkness.(optional)
#define PIN_DOOR       39    // 	Detects whether the vehicle door is open or closed.
#define PIN_SD_MOSI    40    // Master Out, Slave IN,Sends data from ESP32 to the SD card.  SD card saves info so ESP32 provides that info through wire named MOSI
#define PIN_SD_MISO    41    //   Master In, Slave Out	Receives data from the SD card.
#define PIN_SD_SCK     42    //  Provides timing for communication with the SD card.           -------------?
#define PIN_LED_G      45    // Shows the normal or safe status.
#define PIN_SD_CS      46    // Selects the SD card for communication.               -----------?
#define PIN_RADAR_RX   47    // 	Receives data from the RD-03D radar sensor.
#define PIN_BUZZER     48    // active buzzer
#define PIN_BUTTON      0    // Allows the user to silence an alarm or mark a false alarm.

// Camera (OV5640, DVP interface). These are the pins used by many ESP32-S3 camera boards.
#define CAM_PIN_XCLK   15
#define CAM_PIN_SIOD    4
#define CAM_PIN_SIOC    5
#define CAM_PIN_D0     11
#define CAM_PIN_D1      9
#define CAM_PIN_D2      8
#define CAM_PIN_D3     10
#define CAM_PIN_D4     12
#define CAM_PIN_D5     18
#define CAM_PIN_D6     17
#define CAM_PIN_D7     16
#define CAM_PIN_VSYNC   6
#define CAM_PIN_HREF    7
#define CAM_PIN_PCLK   13

// -----------------------------------------------------------------------------
// 2) VEHICLE INPUT POLARITY
//    The PC817 optocoupler board pulls its output LOW when its input is energised.
//    Wire the inputs so that: door OPEN -> input energised, ignition ON -> input energised.
//    If your wiring is the other way round, change 1 to 0.
// -----------------------------------------------------------------------------
#define DOOR_OPEN_WHEN_LOW      1
#define IGNITION_ON_WHEN_LOW    1
#define VEHICLE_DEBOUNCE_MS     200   // input must be stable this long to count

// -----------------------------------------------------------------------------
// 3) TIMING
// -----------------------------------------------------------------------------
#define POLL_INTERVAL_MS    1000   // polling interval, one full decision cycle per second
#define FAST_TICK_MS          20   // Fast Tick Interval	Checks PIR, radar and button every 20 milliseconds.
#define WDT_TIMEOUT_S         20   // watchdog Timeout: Restarts ESP32 if the main program gets stuck for 20 seconds.
#define LOG_INTERVAL_MS     5000   // Saves a routine status message to the SD card every 5 seconds while monitoring.
#define LOG_IN_USE_MS      60000   // Saves a status message every 60 seconds while the car is in use.
#define SENSOR_STALE_MS     5000   // 	If a sensor has no valid reading for 5 seconds, its reading is considered outdated or invalid.

// -----------------------------------------------------------------------------
// 4) SENSOR SETTINGS
// -----------------------------------------------------------------------------
#define PIR_HOLD_MS          5000  // PIR motion counts as "recent" for 5 s
#define RADAR_HOLD_MS        5000  // radar target counts as "recent" for 5 s
#define RADAR_ALIVE_MS       2000  // radar is "alive" if a frame arrived in the last 2 s
#define RADAR_MAX_RANGE_M     3.5f // ignore targets farther than a car cabin
#define RADAR_BAUD         256000
#define DEBUG_RADAR_RAW         0  // 1 = print raw radar bytes (use if radar values look wrong)

#define CAM_DARK_THRESHOLD   40.0f // picture darker than this -> switch IR illuminator on
#define CAM_IR_SETTLE_MS      200  // wait after switching IR on, before the picture
#define CAM_MAX_PIXELS     (160 * 120)
#define CO2_CAMERA_TRIGGER  1000.0f// also take a picture if CO2 is above this (ppm)

// -----------------------------------------------------------------------------
// 5) SELF-TEST
//    1 = ANY failed module stops the system in FAULT mode (as in the proposal flow chart).
//    0 = only the temperature sensor is mandatory; other failures are just warnings.
// -----------------------------------------------------------------------------
#ifndef SELFTEST_STRICT
#define SELFTEST_STRICT 1
#endif

// -----------------------------------------------------------------------------
// 6) OPTIONAL WI-FI NOTIFICATION (never needed for the alarm itself)
//    Set to 1 and fill in include/secrets.h to get a phone notification.
// -----------------------------------------------------------------------------
#ifndef WIFI_ENABLED
#define WIFI_ENABLED 0
#endif
#define WIFI_CONNECT_TIMEOUT_MS 10000
