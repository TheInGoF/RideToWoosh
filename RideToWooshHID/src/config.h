// Central constants: version, names, limits.
#pragma once

#define FW_VERSION       "2.0.0"

// Bluetooth keyboard name and SSID of the setup access point.
#define DEVICE_NAME      "RideToWooshHID"
// Name in the home network: http://ridetowoosh.local
#define HOSTNAME         "ridetowoosh"
// Default password of the setup access point. It is public (it is in the
// repository); it can be changed in the settings.
#define AP_DEFAULT_PASS  "ridetowoosh"

// Where the updater looks for new firmware.
#define UPDATE_REPO      "TheInGoF/RideToWoosh"
#define UPDATE_ASSET     "firmware-esp32s3.bin"
