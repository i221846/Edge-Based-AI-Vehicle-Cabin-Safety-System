#pragma once
#include "Arduino.h"

class TwoWire {
 public:
  bool begin(int = -1, int = -1, uint32_t = 0) { return true; }
  void setClock(uint32_t) {}
  void beginTransmission(uint8_t addr) { addr_ = addr; tx_n_ = 0; }
  size_t write(uint8_t b) { if (tx_n_ < sizeof tx_) tx_[tx_n_++] = b; return 1; }
  uint8_t endTransmission() { return sim_i2c_write(addr_, tx_, tx_n_); }
  uint8_t requestFrom(uint8_t addr, uint8_t n) {
    rx_n_ = sim_i2c_read(addr, rx_, n);
    rx_i_ = 0;
    return static_cast<uint8_t>(rx_n_);
  }
  int available() { return static_cast<int>(rx_n_ - rx_i_); }
  int read() { return rx_i_ < rx_n_ ? rx_[rx_i_++] : -1; }
 private:
  uint8_t addr_ = 0;
  uint8_t tx_[16];
  size_t tx_n_ = 0;
  uint8_t rx_[32];
  size_t rx_n_ = 0, rx_i_ = 0;
};
extern TwoWire Wire;
