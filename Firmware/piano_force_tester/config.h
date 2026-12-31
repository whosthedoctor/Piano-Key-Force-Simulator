// config.h - pins and constants for the piano key force tester
// Board: ESP32-S3-DevKitC-1 N8R8 (Arduino-ESP32 core 3.x)
#pragma once

// ---------------- Pins (match the schematic pin list) ----------------
// TMC2209 (Adafruit #6121)
#define PIN_STEP        4
#define PIN_DIR         5
#define PIN_EN          6    // LOW = driver on. Board has a 20k pull-down, so it is ON at boot until we drive it.
#define PIN_TMC_TX      17   // through R1 1k to the TMC "serial" pin
#define PIN_TMC_RX      18   // direct to the TMC "serial" pin

// Shared SPI bus (microSD #254 + ADS1220)
#define PIN_SPI_SCK     12
#define PIN_SPI_MOSI    11
#define PIN_SPI_MISO    13
#define PIN_SD_CS       9
#define PIN_SD_CD       10   // card detect, read with pull-up
#define PIN_ADS_CS      7
#define PIN_ADS_DRDY    14

// DRV5056A3 Hall sensor analog out
#define PIN_HALL        1    // ADC1_CH0

// ---------------- Motion ----------------
// NEMA17 200 full steps/rev, GT2 belt on a 20-tooth pulley = 40 mm per rev.
#define FULL_STEPS_PER_REV   200
#define MICROSTEPS           16
#define MM_PER_REV           40.0f
#define STEPS_PER_MM         (FULL_STEPS_PER_REV * MICROSTEPS / MM_PER_REV)   // 80 steps/mm

// Flip this if "down" moves the probe up.
#define DIR_DOWN_IS_HIGH     true

#define MOTOR_RMS_MA         350     // low on purpose: limits how hard a stall can push on the 1 kg cell
#define ACCEL_MM_S2          500.0f
#define MAX_SPEED_MM_S       150.0f
#define MAX_TRAVEL_MM        120.0f  // longest move allowed while searching for the key (150 mm rail)

// TMC2209
#define R_SENSE              0.05f   // Adafruit #6121 sense resistor (from Adafruit's schematic)
#define TMC_ADDRESS          0       // MS1 and MS2 tied to GND
#define TMC_BAUD             115200

// ---------------- Force ----------------
#define FORCE_LIMIT_G        700.0f  // firmware stop, under the 1 kg cell rating
#define TOUCH_THRESHOLD_G    3.0f    // touch-off: first contact with the key top
#define TOUCH_SPEED_MM_S     0.5f
#define BACKOFF_MM           2.0f    // how far above the key to park after homing

// Default calibration, replaced by the "cal" command and saved to flash.
#define DEFAULT_G_PER_COUNT  0.0001f

// ---------------- Logging ----------------
#define MAX_SAMPLES_PSRAM    200000  // 16 bytes each, about 3.2 MB in PSRAM
#define MAX_SAMPLES_HEAP     15000   // fallback if PSRAM is missing
