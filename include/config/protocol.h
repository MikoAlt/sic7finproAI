#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <Arduino.h>

enum PacketType {
  PKT_SESSION_START = 1, // Payload: "SSID,PASS,ROOM_ID,DELAY"
  PKT_SESSION_STOP = 2,  // Payload: "EVICT"
  PKT_STATUS = 3,         // Payload: "IP_ADDR" (Slave -> Master)
  PKT_HEARTBEAT = 4,      // Empty payload
  PKT_ACK = 5             // Empty payload, uses seq to ACK
};

typedef struct struct_message {
  uint8_t type; 
  uint8_t seq;
  char payload[126]; 
} struct_message;

#endif
