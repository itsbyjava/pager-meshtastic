# Meshtastic integration — shared WLAN / TCP client

Status: first software integration is implemented in the TasticPager firmware. Hardware-to-hardware testing is still pending.

## Chosen architecture

- **Heltec WiFi LoRa 32 V3.2:** runs TasticPager firmware, OLED, dashboard and Meshtastic TCP client.
- **Heltec WiFi LoRa 32 V4.3:** runs the matching Meshtastic firmware and acts as the LoRa radio node.
- Both boards join the same existing 2.4 GHz WLAN as clients. They do not create a TasticPager setup hotspot.
- The V3.2 connects over the local WLAN to the V4.3 Meshtastic Client API using TCP port 4403. No UART wires are required for this architecture.

Meshtastic documents TCP Client API access on port 4403 and Wi-Fi network configuration for supported nodes. The Meshtastic Arduino library provides the Protobuf definitions used by the TasticPager TCP client.

## Identify V4.3 before flashing

Heltec currently documents two different V4.3 variants:

- **V4.3 R2:** ESP32-S3R2, 2 MB PSRAM. Meshtastic firmware target family: `heltec-v4`.
- **V4.3 R8:** ESP32-S3R8, 8 MB PSRAM. Meshtastic firmware target family: `heltec-v4-r8`.

Do not infer the revision from the V4.3 silkscreen alone. Read the MCU marking / board label and select the matching device target in the Meshtastic Web Flasher. Heltec's V4.3 guidance specifies firmware newer than 2.7.20 for R2 and newer than 2.7.25 for R8; choose a current stable release that satisfies the corresponding minimum.

## Configure the V4.3 Meshtastic radio

1. Flash the matching official Meshtastic firmware to the V4.3 only. Do not replace the TasticPager firmware on V3.2.
2. Connect to the Meshtastic V4.3 using the Meshtastic app over Bluetooth or USB.
3. In Device configuration → Network, enable Wi-Fi and configure the existing 2.4 GHz network: SSID `TasticPager` and the local WLAN password.
4. Confirm the V4.3 receives a LAN IP address. Find it in the router's DHCP/client list or in the Meshtastic app/device connection details.
5. Confirm that network clients can reach the V4.3 on TCP port 4403. Keep both Heltec boards on the same non-isolated LAN; guest Wi-Fi or client isolation can block this.

## Configure the TasticPager V3.2

1. Open the TasticPager dashboard from the V3.2 IP address.
2. In **Meshtastic-Funkmodul**, enable reception.
3. Enter the V4.3 IP address and port `4403`.
4. Save the settings. The dashboard should report the Meshtastic TCP connection as connected.
5. Send a test text message over the Meshtastic mesh. The message should appear as the most recent received text.

## Current message-to-alert behavior

- The V3.2 client requests the Meshtastic Protobuf Client API configuration after connecting and maintains the TCP connection with periodic heartbeats.
- The initial receiver handles decoded `TEXT_MESSAGE_APP` packets. Other Meshtastic packet types are ignored for now.
- A selected and enabled Melde-Schleife triggers the on-screen test alarm only when the received text begins with that group's configured alarm code (for example `FW001`).
- Unselected or disabled groups do not trigger the pager.
- Alarm outputs remain software simulation only. No physical LED, vibration motor or speaker is driven.

## Important limitations and safety

- The TCP integration has only been build-checked; it has not yet been verified against a live V4.3 Meshtastic radio.
- The Meshtastic V4.3 network/API address and channel configuration must be tested on the user's actual WLAN.
- The dashboard/API has no authentication yet. Only use it on a trusted, isolated network. TCP port 4403 is also a powerful local client interface; do not expose it to the public internet.
- No end-to-end reliability, duplicate/replay rejection, acknowledgements, priority escalation or physical alarm driver has been validated.
- This remains a bench prototype and must not be used as an operational emergency paging receiver.

## References

- Meshtastic TCP Client API (port 4403): https://meshtastic.org/docs/development/device/client-api/
- Meshtastic network connection and Wi-Fi setup: https://meshtastic.org/docs/software/android/user/connections/
- Meshtastic Serial/TCP configuration: https://meshtastic.org/docs/configuration/module/serial/
- Meshtastic Arduino Protobuf driver: https://github.com/meshtastic/Meshtastic-arduino
- Heltec V4.3 R2 / R8 hardware and firmware guidance: https://heltec.org/project/wifi-lora-32-v4-r2
