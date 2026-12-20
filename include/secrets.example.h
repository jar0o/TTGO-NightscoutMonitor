#pragma once

// DO NOT COMMIT YOUR REAL CREDENTIALS.
// Copy to a private include path as secrets.h. Keep both Wi-Fi fields empty
// to add the first network from a phone. An optional seed is used only if
// there are no profiles saved in NVS.

static const char* WIFI_SSID = "";
static const char* WIFI_PASS = "";

// Use a read-only token and a trusted HTTPS endpoint.
static const char* NIGHTSCOUT_URL = "https://example.invalid/api/v1/entries.json?count=1&token=REPLACE_ME";
