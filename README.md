# TasticPager V0.1

Firmware/dashboard starter for Heltec WiFi LoRa 32 V3.2 and V4.3.

## Current scope
- Local Wi-Fi access point and browser dashboard
- Dynamic alert groups (create, rename, delete, enable, multi-select)
- Quiet mode when no groups are selected
- Monochrome OLED status pages
- Simulated LED, vibration and audio alarm outputs
- LittleFS + Preferences configuration persistence
- Separate PlatformIO environments and partition layouts

## Build
Open this folder in VS Code with PlatformIO. Select `heltec_v3_2` or `heltec_v4_3`, upload firmware, then upload the LittleFS filesystem image. Connect to Wi-Fi `TasticPager-Setup` (password `PagerSetup26`) and open `http://192.168.4.1`.

## Important limitations
This is an unbuilt/unverified starter. It does not yet receive Meshtastic messages and does not transmit LoRa. Physical alarm outputs are not enabled. GPIO accessory assignments require checking the exact board revision and schematic. RST is a hardware reset line, not a second readable input; true two-button power-off/wake requires a separate power-latch/wake circuit or a different switch arrangement.

Do not deploy as a life-safety paging device. Treat all alarm functions as experimental until tested and validated end-to-end.
