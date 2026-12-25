// ESP-NOW messages between the start and finish gates.
//
//   finish -> all   PING      every 250 ms: finish clock t1, armed flag, sensor setting,
//                             and what the start panel shows (sent at once if it changes)
//   start  -> finish PONG     reply: t1, start clock t2 when the ping arrived, beam state
//   start  -> finish BREAK    start beam broken at start-clock time t (resent until acked)
//   finish -> start  BREAK_ACK
//   finish -> start  SIM      phone pressed "Test start": act as if the beam broke now
//
// The finish unit turns PING/PONG pairs into a clock offset (lib/core/ClockSync.h)
// and converts the start time into its own clock, so radio delay doesn't
// affect the measured time.
#pragma once
#include <stdint.h>

#include "Config.h"

enum MsgType : uint8_t { MSG_PING = 1, MSG_PONG = 2, MSG_BREAK = 3, MSG_BREAK_ACK = 4, MSG_SIM = 5 };

#pragma pack(push, 1)
struct MsgHeader {
  uint32_t magic;
  uint8_t type;
};

struct PingMsg {
  MsgHeader h;
  uint64_t t1;
  uint8_t armed;
  uint8_t sensorInvert;
  uint8_t brightness;
  uint8_t showMode;   // DisplayInfo::Mode: Message or Result
  uint8_t showWords;  // DisplayInfo::words
  uint32_t showTimeMs;
  char showText[25];  // names are up to 24 characters
};

struct PongMsg {
  MsgHeader h;
  uint64_t t1;
  uint64_t t2;
  uint8_t broken;
  uint8_t blocked;
  uint64_t brokenSince;  // start clock, 0 if the beam is clear
};

struct BreakMsg {
  MsgHeader h;
  uint32_t id;
  uint64_t t;
  uint8_t test;  // 1 = BOOT button or the app's "Test start", not the beam
};

struct BreakAckMsg {
  MsgHeader h;
  uint32_t id;
};

struct SimMsg {
  MsgHeader h;
};
#pragma pack(pop)

// A received message, timestamped as it arrived.
struct RxPacket {
  uint64_t at;
  uint8_t mac[6];
  uint8_t len;
  uint8_t data[64];
};
static_assert(sizeof(PingMsg) <= sizeof(RxPacket::data), "PingMsg must fit in RxPacket");

inline bool validMsg(const uint8_t* data, int len, uint8_t type, int size) {
  if (len != size) return false;
  const MsgHeader* h = (const MsgHeader*)data;
  return h->magic == LINK_MAGIC && h->type == type;
}
