#pragma once
#include <Arduino.h>

// Starter assumptions only; validate against the exact PCB revision/schematic.
#define TP_PIN_PRG       0
#define TP_PIN_OLED_SDA  17
#define TP_PIN_OLED_SCL  18
#define TP_PIN_OLED_RST  21

#if defined(TASTICPAGER_BOARD_V4)
  #define TP_BOARD_NAME "Heltec WiFi LoRa 32 V4.3"
  #define TP_PIN_LED_ONBOARD 35
#elif defined(TASTICPAGER_BOARD_V3)
  #define TP_BOARD_NAME "Heltec WiFi LoRa 32 V3.2"
  #define TP_PIN_LED_ONBOARD 35
#else
  #error "Select a TasticPager board environment in PlatformIO."
#endif

// Intentionally unassigned until the physical modules and safe driver circuits
// are selected and exact board pin availability is verified.
#define TP_PIN_EXT_LED   (-1)
#define TP_PIN_VIBRATION (-1)
#define TP_PIN_AUDIO     (-1)
