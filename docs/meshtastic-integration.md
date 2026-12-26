# Meshtastic integration plan — dual-board prototype

Status: design decision for the next prototype step. No UART pins are assigned and no hardware is wired yet.

## Chosen bench architecture

- **Heltec WiFi LoRa 32 V3.2 = TasticPager controller.** Keep the currently working TasticPager firmware, OLED, local Wi-Fi access point and dashboard on this board.
- **Heltec WiFi LoRa 32 V4.3 = Meshtastic radio companion.** Flash the matching official Meshtastic firmware to this second board. It handles LoRa/Meshtastic networking.
- Connect the boards later with a 3.3 V UART link. TasticPager will act as a Meshtastic client and consume received messages from the companion.

This avoids trying to run stock Meshtastic firmware and the standalone TasticPager firmware on the same ESP32-S3 at the same time. It also keeps the working dashboard board recoverable while the radio side is developed.

## Important: identify the V4.3 variant before flashing

Heltec currently documents two different V4.3 variants:

- **V4.3 R2:** ESP32-S3R2, 2 MB PSRAM. Use the `heltec-v4` Meshtastic firmware family.
- **V4.3 R8:** ESP32-S3R8, 8 MB PSRAM. This is a separate hardware variant with a different pinout; use the `heltec-v4-r8` firmware family.

Do not guess based on the V4.3 name alone. Read the MCU marking / board label and choose the matching firmware in the Meshtastic Web Flasher. Heltec's V4.3 guidance specifies Meshtastic newer than 2.7.20 for R2 and newer than 2.7.25 for R8. Select the current stable release that meets the corresponding minimum and the correct device target.

## Transport

Use the Meshtastic Serial Module in PROTO mode. This exposes the same Protobuf Client API used by Meshtastic apps. The documented default serial baud is 38400.

After selecting safe, free GPIO pins from both exact board pin maps:

1. Configure the V4.3 Meshtastic node with serial.enabled=true, serial.mode=PROTO, and the selected serial.txd / serial.rxd values.
2. Connect radio-node TX to pager RX, radio-node RX to pager TX, and GND to GND.
3. Keep the link at 3.3 V logic. Do not connect the boards' 5 V rails together. Do not choose pins until the exact R2/R8 revision and the V3.2 schematic/pin map have been checked.
4. Verify the stream with a computer/USB-UART test before enabling the client in the pager firmware.

The official Meshtastic Arduino client library supports Serial and Wi-Fi client connections. Review its GPL-3.0 license and project distribution implications before adding it as a dependency.

## Software phases

1. Confirm V4.3 is R2 or R8. Do not flash until identified.
2. Install matching Meshtastic firmware on V4.3 only; leave V3.2 TasticPager firmware intact.
3. Configure and test Meshtastic reception on V4.3 by itself, using EU_868 and the correct antenna.
4. Select and document a non-conflicting UART pin pair for both boards.
5. Test the wired PROTO link and parse text-message packets with the Meshtastic Arduino client.
6. Pass normalized inbound messages to TasticPager's AlertEngine. Match stable group identifiers / configured alarm codes; never trigger on arbitrary text or unselected groups.
7. Add watchdogs, stale-link indication, message validation, duplicate/replay handling and fail-safe output timeouts before any field use.

## Current limitations

- The V0.1 TasticPager firmware still has no Meshtastic receive/transmit implementation.
- No UART pins are assigned and no wires should be connected yet.
- The dashboard's LED, vibration and audio controls are still simulation only.
- Bench prototype only. Do not rely on this as an operational emergency paging receiver.

## References

- Meshtastic Heltec LoRa 32 support: https://meshtastic.org/docs/hardware/devices/heltec-automation/lora32/
- Meshtastic Serial Module / PROTO mode: https://meshtastic.org/docs/configuration/module/serial/
- Meshtastic Client API: https://meshtastic.org/docs/development/device/client-api/
- Meshtastic Arduino client: https://github.com/meshtastic/Meshtastic-arduino
- Heltec V4.3 R2/R8 comparison and firmware guidance: https://heltec.org/project/wifi-lora-32-v4-r2
