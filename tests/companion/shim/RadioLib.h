#pragma once
// A stand-in LR1110 for the companion check (tests/companion): it starts like a working transceiver, sends at once
// (the packets are kept in radiolibSent) and hears only what hear() is given. Only what src/mesh/MeshRadio.cpp uses.
#include "SPI.h"
#include <string>
#include <vector>

#define RADIOLIB_ERR_NONE 0
#define RADIOLIB_ERR_TX_TIMEOUT (-5)
#define RADIOLIB_ERR_LORA_HEADER_DAMAGED (-24)
#define RADIOLIB_NC (0xFFFFFFFF)
#define RADIOLIB_LR11X0_DIO5 (0)
#define RADIOLIB_LR11X0_DIO6 (1)
#define RADIOLIB_LR11X0_LORA_SYNC_WORD_PRIVATE (0x12)
#define RADIOLIB_LR11X0_IRQ_TX_DONE (1UL << 2)
#define RADIOLIB_LR11X0_IRQ_RX_DONE (1UL << 3)
#define RADIOLIB_LR11X0_IRQ_PREAMBLE_DETECTED (1UL << 4)
#define RADIOLIB_LR11X0_IRQ_SYNC_WORD_HEADER_VALID (1UL << 5)
#define RADIOLIB_LR11X0_IRQ_HEADER_ERR (1UL << 6)
#define RADIOLIB_IRQ_TX_DONE 0
#define RADIOLIB_IRQ_RX_DONE 1
#define RADIOLIB_IRQ_PREAMBLE_DETECTED 2
#define RADIOLIB_IRQ_HEADER_VALID 3
#define RADIOLIB_IRQ_HEADER_ERR 4
#define RADIOLIB_IRQ_CRC_ERR 5
#define RADIOLIB_IRQ_TIMEOUT 6
#define RADIOLIB_IRQ_RX_DEFAULT_FLAGS ((1UL << RADIOLIB_IRQ_RX_DONE) | (1UL << RADIOLIB_IRQ_TIMEOUT) | (1UL << RADIOLIB_IRQ_CRC_ERR) | (1UL << RADIOLIB_IRQ_HEADER_ERR))
#define END_OF_MODE_TABLE         \
  {                               \
    Module::MODE_END_OF_TABLE, {} \
  }

inline std::vector<std::string>& radiolibSent() {
  static std::vector<std::string> v;
  return v;
}
class Module {
 public:
  static constexpr int RFSWITCH_MAX_PINS = 5;
  enum OpMode_t : uint8_t { MODE_END_OF_TABLE = 0 };
  struct RfSwitchMode_t {
    uint8_t mode;
    uint32_t values[RFSWITCH_MAX_PINS];
  };
  Module(int, int, int, int, SPIClass&) {}
};
struct LR11x0 {
  enum : uint8_t { MODE_STBY = 1,
                   MODE_RX,
                   MODE_TX,
                   MODE_TX_HP,
                   MODE_TX_HF,
                   MODE_GNSS,
                   MODE_WIFI };
};
enum TcxoVoltage_t : uint8_t { Voltage1V8,
                               Voltage3V3 };
struct ConfigLoRa_t {
  uint32_t frequency, bandwidth;
  uint8_t spreadingFactor, codingRate;
  uint16_t syncWord;
  int8_t power;
  uint16_t preambleLength;
};
class LR1110 {
  uint32_t irq = 0;
  bool shifted = false;
  void (*action)() = nullptr; // MeshRadio's interrupt handler: called when a send ends or a packet is heard
  std::string heard;

 public:
  explicit LR1110(Module*) {}
  TcxoVoltage_t tcxoVoltage = Voltage1V8;
  int16_t begin(const ConfigLoRa_t&) { return RADIOLIB_ERR_NONE; }
  void setRfSwitchTable(const uint32_t*, const Module::RfSwitchMode_t*) {}
  int16_t setRxBoostedGainMode(bool) { return 0; }
  void setIrqAction(void (*f)()) { action = f; }
  int16_t startReceive(uint32_t, uint32_t, uint32_t) {
    irq &= ~RADIOLIB_LR11X0_IRQ_HEADER_ERR;
    return 0;
  }
  // As the LR1110 does: after a damaged header the packets come shifted in its buffer until it goes through standby.
  void hearDamagedHeader() {
    shifted = true;
    irq |= RADIOLIB_LR11X0_IRQ_HEADER_ERR;
    if(action) action();
  }
  int16_t standby() {
    shifted = false;
    return 0;
  }
  int16_t startTransmit(const uint8_t* data, size_t len) {
    radiolibSent().emplace_back((const char*)data, len);
    irq |= RADIOLIB_LR11X0_IRQ_TX_DONE;
    if(action) action();
    return 0;
  }
  int16_t finishTransmit() {
    irq &= ~RADIOLIB_LR11X0_IRQ_TX_DONE;
    return 0;
  }
  uint32_t getIrqFlags() { return irq; }
  int16_t clearIrqFlags(uint32_t f) {
    irq &= ~f;
    return 0;
  }
  void hear(const std::string& packet) {
    heard = shifted ? std::string(4, '\0') + packet.substr(0, packet.size() - 4) : packet;
    irq |= RADIOLIB_LR11X0_IRQ_RX_DONE;
    if(action) action();
  }
  size_t getPacketLength(bool = true) { return heard.size(); }
  int16_t readData(uint8_t* out, size_t n) {
    heard.copy((char*)out, n);
    irq &= ~RADIOLIB_LR11X0_IRQ_RX_DONE;
    return RADIOLIB_ERR_NONE;
  }
  int16_t getLoRaRxHeaderInfo(uint8_t*, bool* crc) {
    if(crc) *crc = true;
    return 0;
  }
  float getRSSI() { return -100; }
  float getSNR() { return 0; }
  uint32_t getTimeOnAir(size_t len) { return uint32_t(len) * 2000; }
  int16_t sleep() { return 0; }
};
class SX1262 : public LR1110 {
 public:
  using LR1110::LR1110;
};
