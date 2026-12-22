// =============================================================================
// sensirion.h  -  Helpers to decode raw bytes from the SHT31 and SCD41 sensors.
// Both sensors (made by Sensirion) send data as 16-bit words, each followed by
// a 1-byte CRC (error check). These functions check the CRC and convert the
// numbers into degrees C, % humidity and ppm CO2.
// =============================================================================
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace cabin {

// CRC-8 used by Sensirion sensors (polynomial 0x31, start value 0xFF).
uint8_t sensirionCrc8(const uint8_t* data, size_t len);

// Checks that a group of 3 bytes [hi, lo, crc] is correct.
bool sensirionWordOk(const uint8_t* three_bytes);

// SHT31: buffer = 6 bytes [T_hi T_lo T_crc H_hi H_lo H_crc]. Returns false on CRC error.
bool parseSht31(const uint8_t* buf6, float* temp_c, float* rh_pct);

// SCD41: buffer = 9 bytes [CO2 + crc, Temp + crc, Hum + crc]. Returns false on CRC error
// or when CO2 is 0 (sensor has not produced a real value yet).
bool parseScd41(const uint8_t* buf9, float* co2_ppm, float* temp_c, float* rh_pct);

// SCD41 "data ready" answer: 3 bytes [hi lo crc]. true if a new measurement waits.
bool scd41DataReady(const uint8_t* buf3);

// Builds [hi, lo, crc] for a 16-bit value (used by tests / the simulator).
void sensirionMakeWord(uint16_t value, uint8_t* out3);

}  // namespace cabin
