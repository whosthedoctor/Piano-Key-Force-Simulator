// ads1220.h - minimal ADS1220 driver (register level, no library)
// Load cell: A+ -> AIN0, A- -> AIN1, excitation E+/E- also feeds REFP0/REFN0,
// so readings are ratiometric (supply drift cancels out).
#pragma once
#include <Arduino.h>
#include <SPI.h>

class ADS1220 {
public:
  // Commands (datasheet SBAS501, section 8.5.3)
  static const uint8_t CMD_RESET = 0x06;
  static const uint8_t CMD_START = 0x08;
  static const uint8_t CMD_RREG  = 0x20;
  static const uint8_t CMD_WREG  = 0x40;

  // Register values
  // REG0: MUX = AIN0/AIN1 (0000), GAIN = 128 (111), PGA enabled (0)
  static const uint8_t REG0 = 0x0E;
  // REG1: DR = 110 (1000 SPS in normal mode), MODE = normal (00), CM = continuous (1), TS off, BCS off
  static const uint8_t REG1 = 0xC4;
  // REG2: VREF = external REFP0/REFN0 (01), no 50/60 Hz filter, PSW open, IDAC off
  static const uint8_t REG2 = 0x40;
  // REG3: IDACs off, DRDY only on the DRDY pin
  static const uint8_t REG3 = 0x00;

  ADS1220(SPIClass &spi, int csPin, int drdyPin)
    : _spi(spi), _cs(csPin), _drdy(drdyPin), _settings(2000000, MSBFIRST, SPI_MODE1) {}

  // Returns true if the registers read back the way they were written.
  bool begin() {
    pinMode(_cs, OUTPUT);
    digitalWrite(_cs, HIGH);
    pinMode(_drdy, INPUT_PULLUP);

    command(CMD_RESET);
    delay(5);

    uint8_t want[4] = {REG0, REG1, REG2, REG3};
    writeRegs(want);
    uint8_t got[4];
    readRegs(got);

    command(CMD_START);
    return memcmp(want, got, 4) == 0;
  }

  bool dataReady() { return digitalRead(_drdy) == LOW; }

  // Call only after dataReady(). Continuous mode: clock out 24 bits directly.
  int32_t read() {
    _spi.beginTransaction(_settings);
    digitalWrite(_cs, LOW);
    uint32_t b0 = _spi.transfer(0xFF);
    uint32_t b1 = _spi.transfer(0xFF);
    uint32_t b2 = _spi.transfer(0xFF);
    digitalWrite(_cs, HIGH);
    _spi.endTransaction();
    int32_t v = (int32_t)((b0 << 16) | (b1 << 8) | b2);
    if (v & 0x800000) v |= 0xFF000000;   // sign-extend 24-bit two's complement
    return v;
  }

  // Blocking read with timeout, for tare/calibration averages.
  bool readBlocking(int32_t &out, uint32_t timeoutMs = 50) {
    uint32_t t0 = millis();
    while (!dataReady()) {
      if (millis() - t0 > timeoutMs) return false;
    }
    out = read();
    return true;
  }

  // Average n samples. Returns false on timeout.
  bool average(int n, float &out) {
    int64_t sum = 0;
    for (int i = 0; i < n; i++) {
      int32_t v;
      if (!readBlocking(v)) return false;
      sum += v;
    }
    out = (float)sum / n;
    return true;
  }

private:
  void command(uint8_t c) {
    _spi.beginTransaction(_settings);
    digitalWrite(_cs, LOW);
    _spi.transfer(c);
    digitalWrite(_cs, HIGH);
    _spi.endTransaction();
  }

  void writeRegs(const uint8_t v[4]) {
    _spi.beginTransaction(_settings);
    digitalWrite(_cs, LOW);
    _spi.transfer(CMD_WREG | (0 << 2) | 3);   // start at reg 0, write 4
    for (int i = 0; i < 4; i++) _spi.transfer(v[i]);
    digitalWrite(_cs, HIGH);
    _spi.endTransaction();
  }

  void readRegs(uint8_t v[4]) {
    _spi.beginTransaction(_settings);
    digitalWrite(_cs, LOW);
    _spi.transfer(CMD_RREG | (0 << 2) | 3);   // start at reg 0, read 4
    for (int i = 0; i < 4; i++) v[i] = _spi.transfer(0xFF);
    digitalWrite(_cs, HIGH);
    _spi.endTransaction();
  }

  SPIClass &_spi;
  int _cs, _drdy;
  SPISettings _settings;
};
