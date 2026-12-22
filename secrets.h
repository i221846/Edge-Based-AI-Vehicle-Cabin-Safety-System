// =============================================================================
// secrets.h  -  Wi-Fi name/password and notification address.
// Only used when WIFI_ENABLED is 1 in config.h. Do NOT upload this file to GitHub
// after you have typed your real password into it.
//
// The simplest notification service is ntfy.sh (free, no account needed):
//   1. Install the "ntfy" app on your phone.
//   2. Subscribe to a long random topic name, e.g.  cabin-alert-8f3k29xq
//   3. Put the same name at the end of NOTIFY_URL below.
// =============================================================================
#pragma once
#define WIFI_SSID      "YOUR_WIFI_NAME"
#define WIFI_PASSWORD  "YOUR_WIFI_PASSWORD"
#define NOTIFY_URL     "https://ntfy.sh/cabin-alert-CHANGE-ME"
