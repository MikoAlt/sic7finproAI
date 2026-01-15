#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <Arduino.h>

enum PacketType {
  PKT_SESSION_START = 1, // Payload: "SSID,PASS,ROOM_ID,DELAY"
  PKT_SESSION_STOP = 2,  // Payload: "EVICT"
  PKT_STATUS = 3          // Payload: "IP_ADDR" (Slave -> Master)
};

typedef struct struct_message {
  uint8_t type; 
  char payload[128]; 
} struct_message;

#endif
