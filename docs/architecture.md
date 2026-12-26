# TasticPager architecture — V0.1

## Hardware targets
- Heltec WiFi LoRa 32 V3.2: ESP32-S3FN8, integrated 8 MB SiP flash, SX1262.
- Heltec WiFi LoRa 32 V4.3 family: ESP32-S3 variant and external 16 MB flash; check the exact silkscreen/revision and matching Heltec datasheet before finalizing flash/PSRAM settings.
- Both target variants use the monochrome 128x64 OLED class and a PRG user switch plus a separate hardware RST switch. The display is not touch enabled.

Official references:
- V3.2 schematic: https://resource.heltec.cn/download/WiFi_LoRa_32_V3/schematic/WiFi_LoRa_32_V3.2_Schematic_Diagram.pdf
- V3.2 specifications: https://resource.heltec.cn/download/WiFi_LoRa_32_V3/HTIT-WB32LA_V3.2.pdf
- V4.3.1 datasheet: https://s.heltec.cn/download/WiFi_LoRa_32_V4/datasheet/WiFi_LoRa_32_V4.3.1_Datasheet.pdf
- Heltec version comparison: https://docs.heltec.org/en/node/esp32/wifi_lora_32/index.html

## Firmware modules planned
1. BoardProfile: board-specific flash, OLED, PRG and future peripheral pin mapping.
2. DisplayUi: monochrome pages/layout descriptors; dashboard controls which pages and widgets are shown.
3. GroupRegistry: dynamic group IDs, names, short names, enabled/selected state and alarm matching rules.
4. AlertEngine: match an inbound Meshtastic application message to selected groups and priority.
5. OutputDrivers: LED/NeoPixel, vibration MOSFET driver and audio driver; simulation and hardware implementations share the same interface.
6. WebConfig: local AP, dashboard, validation and persistent JSON configuration.
7. MeshtasticAdapter: message transport/parser, to be implemented after the Meshtastic firmware integration strategy is chosen.

## Meldegruppen model
Each group has a stable, generated ID independent from the editable title. A group can be:
- configured: exists in the registry;
- enabled: available for use;
- selected: this pager listens for its alarm code.

No selected + enabled groups means RUHEMODUS: local alert outputs remain off. The receiving subsystem, once integrated, may remain powered/listening so the device can still be managed. An incoming unselected alarm must not activate local outputs.

## Output interface
The dashboard simulation is a test mode, not a physical alarm. Hardware output assignments remain disabled until an actual LED, motor and speaker are selected and their drive circuits are checked:
- Addressable LED/LED strip: data pin plus suitable supply/level considerations.
- Vibration motor: MOSFET/transistor driver, flyback protection as appropriate for the selected motor.
- Speaker: correct amplifier or piezo/audio driver; never connect a low-impedance speaker directly to a GPIO.
- Every driver needs a safe boot default (OFF) and a watchdog/timeout.

## Power controls
The PRG user switch is a normal GPIO input (GPIO0 on the documented V4 family); RST is the ESP32 reset/CHIP_PU line. RST cannot be sampled as a second software button while it is held. A true "hold PRG + RST to switch off, then hold both to wake" requires a suitable external power-latch/wake circuit or a revised physical button arrangement. The starter firmware deliberately does not pretend this works in software.

## Meshtastic decision
A stock Meshtastic firmware image and a separate standalone TasticPager firmware cannot both run simultaneously on the same MCU.

**Chosen next prototype architecture:** keep the working TasticPager firmware on the V3.2 controller and use the V4.3 as a separate Meshtastic radio companion. Connect them over the Meshtastic Serial Module in PROTO mode using a documented Protobuf client API. This leaves the current dashboard firmware intact while the radio path is tested independently.

The V4.3 must first be identified as R2 or R8; those variants have different Meshtastic firmware targets and the R8 has a different pinout. No UART pins are assigned and no wiring is approved until the exact V4.3 variant and both board pin maps are verified. See docs/meshtastic-integration.md for the staged bring-up plan.

A Meshtastic firmware fork running TasticPager modules on a single board remains a possible later alternative, but it is not the selected V0.1 integration path.

No LoRa RX/TX is enabled in the current TasticPager firmware. Do not treat this project as an operational emergency paging receiver.

## WLAN / security / field readiness
The TasticPager firmware joins an existing 2.4 GHz WLAN as a client; it does not create an access point. WLAN credentials belong in the local, Git-ignored include/wifi_secrets.h file and must not be committed to the public repository. The dashboard is reached through the IP assigned by the router (or the device-specific mDNS hostname when supported). The configuration API has no user authentication yet. Add authenticated access before any field use. Validate all incoming message signatures/IDs, replay behavior and fail-safe timeout before relying on alerts.
