#include "meshtastic_tcp.h"

#include <WiFi.h>
#include <WiFiClient.h>
#include <Meshtastic.h>
#include <pb_encode.h>
#include <pb_decode.h>
#include <string.h>

namespace {
constexpr uint8_t kMagic0 = 0x94;
constexpr uint8_t kMagic1 = 0xC3;
constexpr size_t kMaxProtoSize = 512;
constexpr size_t kFrameCapacity = kMaxProtoSize + 4;
constexpr uint32_t kReconnectMs = 10000;
constexpr uint32_t kHeartbeatMs = 60000;

WiFiClient tcp;
String targetHost;
uint16_t targetPort = 4403;
bool targetEnabled = false;
bool connectionLogged = false;
uint32_t nextConnectAt = 0;
uint32_t lastHeartbeatAt = 0;
uint8_t rxFrame[kFrameCapacity];
size_t rxFrameSize = 0;
MeshtasticTextCallback textCallback = nullptr;

void dropRxPrefix(size_t count) {
  if (count >= rxFrameSize) { rxFrameSize = 0; return; }
  memmove(rxFrame, rxFrame + count, rxFrameSize - count);
  rxFrameSize -= count;
}

bool sendToRadio(const meshtastic_ToRadio &message) {
  if (!tcp.connected()) return false;
  uint8_t frame[kFrameCapacity] = {kMagic0, kMagic1, 0, 0};
  pb_ostream_t stream = pb_ostream_from_buffer(frame + 4, kMaxProtoSize);
  if (!pb_encode(&stream, meshtastic_ToRadio_fields, &message)) {
    Serial.printf("[MESHTASTIC] Protobuf encode failed: %s\\n", PB_GET_ERROR(&stream));
    return false;
  }
  frame[2] = static_cast<uint8_t>((stream.bytes_written >> 8) & 0xFF);
  frame[3] = static_cast<uint8_t>(stream.bytes_written & 0xFF);
  const size_t frameSize = stream.bytes_written + 4;
  return tcp.write(frame, frameSize) == frameSize;
}

void requestInitialConfig() {
  meshtastic_ToRadio request = meshtastic_ToRadio_init_zero;
  request.which_payload_variant = meshtastic_ToRadio_want_config_id_tag;
  request.want_config_id = (static_cast<uint32_t>(micros()) ^ esp_random()) | 1U;
  if (sendToRadio(request)) Serial.println("[MESHTASTIC] Config request sent");
  lastHeartbeatAt = millis();
}

void sendHeartbeat() {
  meshtastic_ToRadio heartbeat = meshtastic_ToRadio_init_zero;
  heartbeat.which_payload_variant = meshtastic_ToRadio_heartbeat_tag;
  heartbeat.heartbeat = meshtastic_Heartbeat_init_zero;
  if (sendToRadio(heartbeat)) lastHeartbeatAt = millis();
}

void handleFromRadio(const uint8_t *payload, size_t payloadSize) {
  meshtastic_FromRadio message = meshtastic_FromRadio_init_zero;
  pb_istream_t stream = pb_istream_from_buffer(payload, payloadSize);
  if (!pb_decode(&stream, meshtastic_FromRadio_fields, &message)) {
    Serial.printf("[MESHTASTIC] Protobuf decode failed: %s\\n", PB_GET_ERROR(&stream));
    return;
  }

  if (message.which_payload_variant != meshtastic_FromRadio_packet_tag) return;
  const meshtastic_MeshPacket &packet = message.packet;
  if (packet.which_payload_variant != meshtastic_MeshPacket_decoded_tag) return;
  if (packet.decoded.portnum != meshtastic_PortNum_TEXT_MESSAGE_APP) return;

  size_t textSize = packet.decoded.payload.size;
  if (textSize > sizeof(packet.decoded.payload.bytes)) textSize = sizeof(packet.decoded.payload.bytes);
  char text[234];
  if (textSize >= sizeof(text)) textSize = sizeof(text) - 1;
  memcpy(text, packet.decoded.payload.bytes, textSize);
  text[textSize] = '\\0';
  if (textCallback) textCallback(packet.from, packet.to, packet.channel, text);
}

void processRxBuffer() {
  while (rxFrameSize >= 2) {
    if (rxFrame[0] != kMagic0 || rxFrame[1] != kMagic1) {
      dropRxPrefix(1);
      continue;
    }
    if (rxFrameSize < 4) return;
    const size_t payloadSize = (static_cast<size_t>(rxFrame[2]) << 8) | rxFrame[3];
    if (payloadSize == 0 || payloadSize > kMaxProtoSize) {
      Serial.println("[MESHTASTIC] Invalid frame length; resynchronizing");
      dropRxPrefix(2);
      continue;
    }
    const size_t frameSize = payloadSize + 4;
    if (rxFrameSize < frameSize) return;
    handleFromRadio(rxFrame + 4, payloadSize);
    dropRxPrefix(frameSize);
  }
}

void connectToRadio(uint32_t now) {
  if (!targetEnabled || targetHost.isEmpty() || WiFi.status() != WL_CONNECTED) return;
  if (static_cast<int32_t>(now - nextConnectAt) < 0) return;
  nextConnectAt = now + kReconnectMs;
  tcp.stop();
  rxFrameSize = 0;
  Serial.printf("[MESHTASTIC] Connecting to %s:%u...\\n", targetHost.c_str(), targetPort);
  if (tcp.connect(targetHost.c_str(), targetPort, 2500)) {
    tcp.setNoDelay(true);
    connectionLogged = true;
    Serial.println("[MESHTASTIC] TCP connected");
    requestInitialConfig();
  } else {
    Serial.println("[MESHTASTIC] TCP connection failed; retry scheduled");
  }
}
} // namespace

void meshtasticTcpConfigure(bool enabled, const char *host, uint16_t port) {
  const String newHost = (host != nullptr) ? String(host) : String();
  const uint16_t newPort = port ? port : 4403;
  if (targetEnabled == enabled && targetHost == newHost && targetPort == newPort) return;
  tcp.stop();
  rxFrameSize = 0;
  connectionLogged = false;
  targetEnabled = enabled;
  targetHost = newHost;
  targetPort = newPort;
  nextConnectAt = 0;
  if (targetEnabled && !targetHost.isEmpty()) {
    Serial.printf("[MESHTASTIC] Target configured: %s:%u\\n", targetHost.c_str(), targetPort);
  } else {
    Serial.println("[MESHTASTIC] TCP client disabled or target missing");
  }
}

void meshtasticTcpSetTextCallback(MeshtasticTextCallback callback) {
  textCallback = callback;
}

void meshtasticTcpLoop() {
  if (!targetEnabled || targetHost.isEmpty() || WiFi.status() != WL_CONNECTED) {
    if (tcp.connected()) tcp.stop();
    return;
  }
  const uint32_t now = millis();
  if (!tcp.connected()) {
    if (connectionLogged) {
      Serial.println("[MESHTASTIC] TCP disconnected");
      connectionLogged = false;
    }
    connectToRadio(now);
    return;
  }

  while (tcp.available()) {
    if (rxFrameSize >= sizeof(rxFrame)) {
      dropRxPrefix(1);
      Serial.println("[MESHTASTIC] RX buffer full; dropping one byte");
    }
    const int value = tcp.read();
    if (value < 0) break;
    rxFrame[rxFrameSize++] = static_cast<uint8_t>(value);
    processRxBuffer();
  }

  if (now - lastHeartbeatAt >= kHeartbeatMs) sendHeartbeat();
}

bool meshtasticTcpConnected() {
  return targetEnabled && tcp.connected();
}
