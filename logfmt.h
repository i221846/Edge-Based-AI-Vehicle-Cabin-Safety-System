// =============================================================================
// logfmt.h  -  Builds the text lines that are written to the SD card (CSV).
// =============================================================================
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "cabin_monitor.h"
#include "cabin_types.h"

namespace cabin {

// First line of cabin_log.csv.
const char* statusCsvHeader();
// First line of events.csv.
const char* eventCsvHeader();

// One routine status line. epoch = real time in seconds (0 if unknown).
// Returns number of characters written (never more than n-1).
int formatStatusLine(char* buf, size_t n, uint32_t epoch, const SensorSnapshot& s,
                     const MonitorOutput& o, bool alarm_pin_on);

// One event line (e.g. "ALARM_START", "ALARM_END", "SILENCED", "BOOT").
int formatEventLine(char* buf, size_t n, uint32_t t_ms, uint32_t epoch, const char* event,
                    const SensorSnapshot& s, const MonitorOutput& o);

}  // namespace cabin
