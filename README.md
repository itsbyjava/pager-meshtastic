# TasticPager V0.1

Firmware/dashboard starter for Heltec WiFi LoRa 32 V3.2 and V4.3.

## Current scope
- Connects as a WLAN client to an existing 2.4 GHz Wi-Fi network; it does not create its own hotspot
- Dashboard served from the Heltec over the local network
- Device-specific mDNS hostname (for example `http://tasticpager-a1b2c3.local/`) where the client network supports mDNS
- Dynamic alert groups (create, rename, delete, enable, multi-select)
- Quiet mode when no groups are selected
- Monochrome OLED status pages, including WLAN state and assigned IP address
- Meshtastic TCP Client API receiver for decoded text messages (hardware test pending)
- Dashboard configuration of the Meshtastic radio companion IP and TCP port
- Alarm-code matching against enabled + selected alert groups
- Simulated LED, vibration and audio alarm outputs
- LittleFS + Preferences configuration persistence
- Separate PlatformIO environments and partition layouts

## Configure WLAN credentials

The repository is public, so real WLAN credentials are deliberately not stored in Git.

1. Copy `include/wifi_secrets.h.example` to `include/wifi_secrets.h`.
2. Edit the new `wifi_secrets.h` locally and set your WLAN name and password:
   - `TASTIC_WIFI_SSID`: your Wi-Fi network name
   - `TASTIC_WIFI_PASSWORD`: your Wi-Fi password
3. Save the file. The real `wifi_secrets.h` is excluded by `.gitignore` and should not be committed.

Enter the SSID and password of the local network that the device should join. Do not put real passwords into this public repository.

The router must provide a 2.4 GHz WLAN compatible with the ESP32-S3. The Heltec joins that existing WLAN in station/client mode; no TasticPager setup hotspot is created.

## Build and upload

Open this folder in VS Code with PlatformIO. Select `heltec_v3_2` or `heltec_v4_3`, build and upload the firmware, then run **Upload Filesystem Image** to upload the dashboard.

After the device joins the WLAN:
- Read the assigned IP address on the OLED (page 2) or in the PlatformIO serial monitor at 115200 baud.
- Open `http://<device-ip>/` from a phone or PC on the same local network.
- On networks with mDNS support, use the device-specific hostname printed in the serial monitor, such as `http://tasticpager-a1b2c3.local/`.

The dashboard remains available only while the board is connected to the same reachable local network. If the router uses client isolation or a guest network, devices may not be able to reach the dashboard.

## Meshtastic radio companion

The intended setup uses the V3.2 as TasticPager and the V4.3 as a separate Meshtastic radio. Both join the same WLAN. Enable Wi-Fi on the Meshtastic node, then enter its IP address and TCP port `4403` in the dashboard's **Meshtastic-Funkmodul** panel. The radio companion must be the correct V4.3 R2 or R8 firmware target; see `docs/meshtastic-integration.md`.

## Important limitations
This is an experimental starter. The Meshtastic TCP text receiver has been implemented and compile-checked, but it has not yet been hardware-tested against a live Meshtastic V4.3 node. TasticPager does not transmit LoRa. Physical alarm outputs are not enabled. GPIO accessory assignments require checking the exact board revision and schematic. RST is a hardware reset line, not a second readable input; true two-button power-off/wake requires a separate power-latch/wake circuit or a different switch arrangement.

Do not deploy as a life-safety paging device. Treat all alarm functions as experimental until tested and validated end-to-end.
