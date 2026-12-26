#pragma once

#include <Arduino.h>
#include <stdint.h>

using MeshtasticTextCallback = void (*)(uint32_t from, uint32_t to, uint8_t channel, const char *text);

// Connects to a Meshtastic node's TCP Client API on the local network (default port 4403).
void meshtasticTcpConfigure(bool enabled, const char *host, uint16_t port = 4403);
void meshtasticTcpSetTextCallback(MeshtasticTextCallback callback);
void meshtasticTcpLoop();
bool meshtasticTcpConnected();
