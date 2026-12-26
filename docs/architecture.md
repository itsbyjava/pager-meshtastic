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
A stock Meshtastic firmware image and a separate standalone TasticPager firmware cannot both run simultaneously on the same MCU. A later implementation must choose a maintainable integration architecture, preferably:
- a TasticPager fork/module built within the Meshtastic firmware tree, or
- a second Meshtastic radio node connected to the pager controller over a documented serial/BLE interface.

No LoRa RX/TX is enabled in V0.1. Do not treat this project as an operational emergency paging receiver.

## Security / field readiness
V0.1 is for bench development only. The AP passphrase is a development default and should be changed. The configuration API has no user authentication yet. Add a pairing/credential flow and authenticated remote control before any field use. Validate all incoming message signatures/IDs, replay behavior and fail-safe timeout before relying on alerts.
