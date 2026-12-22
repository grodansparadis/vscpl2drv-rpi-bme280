// bme280sensor.cpp:
//
// This file is part of the VSCP (https://www.vscp.org)
//
// The MIT License (MIT)
//
// Copyright © 2000-2026 Ake Hedman and contributors, the VSCP Project
// <info@vscp.org>
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.
//
//
//  The BME280 chip layer. The chip is read with Bosch Sensortec's BME280
//  Sensor API (bme280.c, BSD-3-Clause), compiled with floating point
//  compensation. The simulated sensor has the registers the API uses: chip
//  id, soft reset, NVM status, calibration data, the control registers and
//  the readings, worked out from the wanted values by inverting the
//  compensation formulas of the API.
//

#include <chrono>
#include <cmath>
#include <thread>
#include <vector>

#include <stdlib.h>
#include <string.h>

#include "bme280sensor.h"

///////////////////////////////////////////////////////////////////////////////
// The simulated sensor
//

#define SIM_REG_CALIB1 0x88 // 26 bytes: dig_T1-dig_P9, (0xA0), dig_H1
#define SIM_REG_CALIB2 0xE1 // 7 bytes: dig_H2-dig_H6

// The readings of a measurement that is skipped (oversampling 0)
#define SIM_SKIPPED_20BIT 0x80000
#define SIM_SKIPPED_16BIT 0x8000

// Calibration data: the example values of the datasheet for temperature and
// pressure, and values of a real chip for the humidity
struct sim_calib_t {
  uint16_t t1;
  int16_t t2;
  int16_t t3;
  uint16_t p1;
  int16_t p2;
  int16_t p3;
  int16_t p4;
  int16_t p5;
  int16_t p6;
  int16_t p7;
  int16_t p8;
  int16_t p9;
  uint8_t h1;
  int16_t h2;
  uint8_t h3;
  int16_t h4;
  int16_t h5;
  int8_t h6;
};

static const sim_calib_t g_simCalib = {
  27504, 26435, -1000, 36477, -10685, 3024, 2855, 140, -7, 15500, -14600, 6000, 75, 362, 0, 313, 50, 30,
};

///////////////////////////////////////////////////////////////////////////////
// The compensation of the Bosch API (double), for the simulated sensor
//

static double
simCalcTemperature(const sim_calib_t &c, uint32_t adc, int32_t &tfine)
{
  double var1 = ((adc / 16384.0) - (c.t1 / 1024.0)) * c.t2;
  double var2 = (adc / 131072.0) - (c.t1 / 8192.0);
  var2        = (var2 * var2) * c.t3;
  tfine       = static_cast<int32_t>(var1 + var2);
  return (var1 + var2) / 5120.0;
}

static double
simCalcPressure(const sim_calib_t &c, uint32_t adc, int32_t tfine)
{
  double var1 = (tfine / 2.0) - 64000.0;
  double var2 = var1 * var1 * c.p6 / 32768.0;
  var2        = var2 + var1 * c.p5 * 2.0;
  var2        = (var2 / 4.0) + (c.p4 * 65536.0);
  double var3 = c.p3 * var1 * var1 / 524288.0;
  var1        = (var3 + c.p2 * var1) / 524288.0;
  var1        = (1.0 + var1 / 32768.0) * c.p1;
  if (var1 <= 0) {
    return 0;
  }
  double p = 1048576.0 - adc;
  p        = (p - (var2 / 4096.0)) * 6250.0 / var1;
  var1     = c.p9 * p * p / 2147483648.0;
  var2     = p * c.p8 / 32768.0;
  return p + (var1 + var2 + c.p7) / 16.0;
}

static double
simCalcHumidity(const sim_calib_t &c, uint32_t adc, int32_t tfine)
{
  double var1 = tfine - 76800.0;
  double var2 = c.h4 * 64.0 + (c.h5 / 16384.0) * var1;
  double var3 = adc - var2;
  double var4 = c.h2 / 65536.0;
  double var5 = 1.0 + (c.h3 / 67108864.0) * var1;
  double var6 = 1.0 + (c.h6 / 67108864.0) * var1 * var5;
  var6        = var3 * var4 * (var5 * var6);
  return var6 * (1.0 - c.h1 * var6 / 524288.0);
}

// The reading (lo-hi) that gives the value, for a function that rises
// (bRising) or falls with the reading
template<typename F>
static uint32_t
simInvert(F f, double value, uint32_t lo, uint32_t hi, bool bRising)
{
  while (lo < hi) {
    uint32_t mid = lo + (hi - lo) / 2;
    if (bRising ? (f(mid) < value) : (f(mid) > value)) {
      lo = mid + 1;
    }
    else {
      hi = mid;
    }
  }
  return lo;
}

///////////////////////////////////////////////////////////////////////////////
// Constructor
//

CBme280::CBme280(void)
{
  m_address      = BME280_ADDRESS_LOW;
  m_bus          = BUS_I2C;
  m_bOpen        = false;
  m_bInitialized = false;
  memset(&m_dev, 0, sizeof(m_dev));
  memset(&m_settings, 0, sizeof(m_settings));

  m_bSimPresent = false;
  memset(m_simRegs, 0, sizeof(m_simRegs));
  m_simTemperature = 20;
  m_simHumidity    = 50;
  m_simPressure    = 101325;
}

///////////////////////////////////////////////////////////////////////////////
// Destructor
//

CBme280::~CBme280(void)
{
  close();
}

///////////////////////////////////////////////////////////////////////////////
// open
//

bool
CBme280::open(const std::string &device, uint8_t address, uint32_t spiSpeed, std::string &errmsg)
{
  close();
  m_device       = device;
  m_address      = address;
  m_bInitialized = false;

  // Simulated sensor: "simulate:<°C>,<%RH>,<Pa>" (it answers at 0x76) or
  // "simulate:none" (no sensor: it does not answer)
  if (0 == device.rfind(BME280_SIMULATE, 0)) {
    std::string what = device.substr(strlen(BME280_SIMULATE));
    if ("none" == what) {
      m_bSimPresent = false;
    }
    else {
      std::vector<std::string> parts;
      size_t start = 0;
      while (true) {
        size_t pos = what.find(',', start);
        parts.push_back(what.substr(start, (std::string::npos == pos) ? std::string::npos : pos - start));
        if (std::string::npos == pos) {
          break;
        }
        start = pos + 1;
      }
      double v[3] = { 0, 0, 0 };
      bool ok     = (3 == parts.size());
      for (size_t i = 0; ok && (i < parts.size()); i++) {
        char *pend = NULL;
        v[i]       = strtod(parts[i].c_str(), &pend);
        ok         = !parts[i].empty() && (NULL != pend) && (0 == *pend);
      }
      ok = ok && (v[0] >= -40) && (v[0] <= 85) && (v[1] >= 0) && (v[1] <= 100) && (v[2] >= 30000) && (v[2] <= 110000);
      if (!ok) {
        errmsg = "'" + device +
                 "' is not a simulated sensor (simulate:<-40-85 °C>,<0-100 %RH>,<30000-110000 Pa> or simulate:none)";
        return false;
      }
      m_simTemperature = v[0];
      m_simHumidity    = v[1];
      m_simPressure    = v[2];
      m_bSimPresent    = (BME280_ADDRESS_LOW == address);
    }

    // The chip's registers after power on, with the calibration data
    memset(m_simRegs, 0, sizeof(m_simRegs));
    m_simRegs[BME280_REG_CHIP_ID] = BME280_CHIP_ID;
    const sim_calib_t &c          = g_simCalib;
    const uint16_t words[12]      = { c.t1,
                                      static_cast<uint16_t>(c.t2),
                                      static_cast<uint16_t>(c.t3),
                                      c.p1,
                                      static_cast<uint16_t>(c.p2),
                                      static_cast<uint16_t>(c.p3),
                                      static_cast<uint16_t>(c.p4),
                                      static_cast<uint16_t>(c.p5),
                                      static_cast<uint16_t>(c.p6),
                                      static_cast<uint16_t>(c.p7),
                                      static_cast<uint16_t>(c.p8),
                                      static_cast<uint16_t>(c.p9) };
    for (int i = 0; i < 12; i++) {
      m_simRegs[SIM_REG_CALIB1 + 2 * i]     = words[i] & 0xFF;
      m_simRegs[SIM_REG_CALIB1 + 2 * i + 1] = (words[i] >> 8) & 0xFF;
    }
    m_simRegs[SIM_REG_CALIB1 + 25] = c.h1;
    m_simRegs[SIM_REG_CALIB2]      = static_cast<uint16_t>(c.h2) & 0xFF;
    m_simRegs[SIM_REG_CALIB2 + 1]  = (static_cast<uint16_t>(c.h2) >> 8) & 0xFF;
    m_simRegs[SIM_REG_CALIB2 + 2]  = c.h3;
    m_simRegs[SIM_REG_CALIB2 + 3]  = static_cast<uint8_t>((c.h4 >> 4) & 0xFF);
    m_simRegs[SIM_REG_CALIB2 + 4]  = static_cast<uint8_t>((c.h4 & 0x0F) | ((c.h5 & 0x0F) << 4));
    m_simRegs[SIM_REG_CALIB2 + 5]  = static_cast<uint8_t>((c.h5 >> 4) & 0xFF);
    m_simRegs[SIM_REG_CALIB2 + 6]  = static_cast<uint8_t>(c.h6);
    // The readings before the first measurement
    m_simRegs[0xF7] = 0x80;
    m_simRegs[0xFA] = 0x80;
    m_simRegs[0xFD] = 0x80;

    m_bus   = BUS_SIM;
    m_bOpen = true;
    return true;
  }

  if (0 == device.rfind(BME280_SPIDEV, 0)) {
    m_bus = BUS_SPI;
    // SPI mode 0 (the BME280 also takes mode 3)
    if (!m_spi.open(device, spiSpeed, 0, errmsg)) {
      return false;
    }
    m_bOpen = true;
    return true;
  }

  m_bus = BUS_I2C;
  if (!m_i2c.open(device, address, errmsg)) {
    return false;
  }
  m_bOpen = true;
  return true;
}

///////////////////////////////////////////////////////////////////////////////
// close
//

void
CBme280::close(void)
{
  if (m_bOpen && m_bInitialized) {
    // Sleep mode (it goes back to sleep after a forced measurement anyway)
    bme280_set_sensor_mode(BME280_POWERMODE_SLEEP, &m_dev);
  }
  m_i2c.close();
  m_spi.close();
  m_bOpen        = false;
  m_bInitialized = false;
}

///////////////////////////////////////////////////////////////////////////////
// busRead
//
// The Bosch API sets the read bit of the register address on SPI
//

BME280_INTF_RET_TYPE
CBme280::busRead(uint8_t reg, uint8_t *pdata, uint32_t len, void *intf_ptr)
{
  CBme280 *p = static_cast<CBme280 *>(intf_ptr);
  if ((NULL == p) || !p->m_bOpen) {
    return -1;
  }

  switch (p->m_bus) {

    case BUS_SIM:
      if (!p->m_bSimPresent) {
        return -1;
      }
      for (uint32_t i = 0; i < len; i++) {
        pdata[i] = p->m_simRegs[(reg + i) & 0xFF];
      }
      return 0;

    case BUS_SPI: {
      std::vector<uint8_t> tx(len + 1, 0);
      std::vector<uint8_t> rx(len + 1, 0);
      tx[0] = reg;
      if (!p->m_spi.transfer(tx.data(), rx.data(), len + 1)) {
        return -1;
      }
      memcpy(pdata, rx.data() + 1, len);
      return 0;
    }

    default:
      return p->m_i2c.writeRead(&reg, 1, pdata, len) ? 0 : -1;
  }
}

///////////////////////////////////////////////////////////////////////////////
// busWrite
//
// The Bosch API writes several registers as the first value followed by
// address and value pairs
//

BME280_INTF_RET_TYPE
CBme280::busWrite(uint8_t reg, const uint8_t *pdata, uint32_t len, void *intf_ptr)
{
  CBme280 *p = static_cast<CBme280 *>(intf_ptr);
  if ((NULL == p) || !p->m_bOpen || (0 == len)) {
    return -1;
  }

  if (BUS_SIM == p->m_bus) {
    if (!p->m_bSimPresent) {
      return -1;
    }
    p->simWrite(reg, pdata[0]);
    for (uint32_t i = 1; i + 1 < len; i += 2) {
      p->simWrite(pdata[i], pdata[i + 1]);
    }
    return 0;
  }

  std::vector<uint8_t> buf(len + 1);
  buf[0] = reg;
  memcpy(buf.data() + 1, pdata, len);

  if (BUS_SPI == p->m_bus) {
    std::vector<uint8_t> rx(len + 1, 0);
    return p->m_spi.transfer(buf.data(), rx.data(), len + 1) ? 0 : -1;
  }
  return p->m_i2c.write(buf.data(), len + 1) ? 0 : -1;
}

///////////////////////////////////////////////////////////////////////////////
// busDelay
//

void
CBme280::busDelay(uint32_t period, void *intf_ptr)
{
  CBme280 *p = static_cast<CBme280 *>(intf_ptr);
  if ((NULL != p) && (BUS_SIM == p->m_bus)) {
    return; // The simulated sensor is never busy
  }
  std::this_thread::sleep_for(std::chrono::microseconds(period));
}

///////////////////////////////////////////////////////////////////////////////
// probe
//

bool
CBme280::probe(void)
{
  uint8_t id = 0;
  return (0 == busRead(BME280_REG_CHIP_ID | (isSpi() ? 0x80 : 0), &id, 1, this)) && (BME280_CHIP_ID == id);
}

///////////////////////////////////////////////////////////////////////////////
// init
//

bool
CBme280::init(std::string &errmsg)
{
  m_bInitialized = false;
  if (!m_bOpen) {
    errmsg = "is not open";
    return false;
  }

  memset(&m_dev, 0, sizeof(m_dev));
  m_dev.intf     = isSpi() ? BME280_SPI_INTF : BME280_I2C_INTF;
  m_dev.intf_ptr = this;
  m_dev.read     = busRead;
  m_dev.write    = busWrite;
  m_dev.delay_us = busDelay;

  // The chip id first, to tell what answers (bme280_init() does not keep a
  // wrong one)
  uint8_t id = 0;
  if (BME280_OK != bme280_get_regs(BME280_REG_CHIP_ID, &id, 1, &m_dev)) {
    errmsg = "does not answer";
    return false;
  }
  if (BME280_CHIP_ID != id) {
    char buf[100];
    snprintf(buf,
             sizeof(buf),
             "chip id is 0x%02X, not 0x%02X: not a BME280%s",
             id,
             BME280_CHIP_ID,
             (BME280_BMP280_CHIP_ID == id) ? " (a BMP280, which has no humidity sensor)" : "");
    errmsg = buf;
    return false;
  }

  // Soft reset, NVM copy and calibration data
  int8_t rslt = bme280_init(&m_dev);
  if (BME280_OK != rslt) {
    if (BME280_E_COMM_FAIL == rslt) {
      errmsg = "does not answer";
    }
    else {
      errmsg = "init failed (BME280 API error " + std::to_string(rslt) + ")";
    }
    return false;
  }

  m_bInitialized = true;
  return true;
}

///////////////////////////////////////////////////////////////////////////////
// startMeasurement
//

bool
CBme280::startMeasurement(const bme280_settings_t &s)
{
  if (!m_bInitialized) {
    return false;
  }
  m_settings = s;

  // The pressure and the humidity are compensated with the temperature, so
  // it is always measured (x1 if it is not wanted)
  struct bme280_settings conf;
  memset(&conf, 0, sizeof(conf));
  conf.osr_t        = s.osTemperature ? s.osTemperature : BME280_OVERSAMPLING_1X;
  conf.osr_p        = s.osPressure;
  conf.osr_h        = s.osHumidity;
  conf.filter       = s.filter;
  conf.standby_time = BME280_STANDBY_TIME_0_5_MS; // Not used in forced mode
  if (BME280_OK != bme280_set_sensor_settings(BME280_SEL_ALL_SETTINGS, &conf, &m_dev)) {
    return false;
  }

  return BME280_OK == bme280_set_sensor_mode(BME280_POWERMODE_FORCED, &m_dev);
}

///////////////////////////////////////////////////////////////////////////////
// readData
//

bool
CBme280::readData(bme280_data_t &data, bool &bReady)
{
  memset(&data, 0, sizeof(data));
  bReady = false;
  if (!m_bInitialized) {
    return false;
  }

  // Still measuring?
  uint8_t status = 0;
  if (BME280_OK != bme280_get_regs(BME280_REG_STATUS, &status, 1, &m_dev)) {
    return false;
  }
  if (status & BME280_STATUS_MEAS_DONE) {
    return true;
  }

  struct bme280_data d;
  memset(&d, 0, sizeof(d));
  if (BME280_OK != bme280_get_sensor_data(BME280_ALL, &d, &m_dev)) {
    return false;
  }
  bReady = true;

  // A value whose oversampling is 0 is not measured (the chip gives a
  // placeholder that the compensation turns into a number), and the
  // temperature is not wanted
  data.bTemperature = (0 != m_settings.osTemperature);
  data.temperature  = d.temperature;
  data.bPressure    = (0 != m_settings.osPressure);
  data.pressure     = d.pressure;
  data.bHumidity    = (0 != m_settings.osHumidity);
  data.humidity     = d.humidity;
  return true;
}

///////////////////////////////////////////////////////////////////////////////
// measurementTime
//

int
CBme280::measurementTime(const bme280_settings_t &s)
{
  struct bme280_settings conf;
  memset(&conf, 0, sizeof(conf));
  conf.osr_t  = s.osTemperature ? s.osTemperature : BME280_OVERSAMPLING_1X;
  conf.osr_p  = s.osPressure;
  conf.osr_h  = s.osHumidity;
  conf.filter = s.filter;
  uint32_t us = 0;
  bme280_cal_meas_delay(&us, &conf);
  return static_cast<int>((us + 999) / 1000);
}

///////////////////////////////////////////////////////////////////////////////
// oversamplingCode
//

int
CBme280::oversamplingCode(int factor)
{
  static const int factors[6] = { 0, 1, 2, 4, 8, 16 };
  for (int i = 0; i < 6; i++) {
    if (factors[i] == factor) {
      return i; // BME280_NO_OVERSAMPLING ... BME280_OVERSAMPLING_16X
    }
  }
  return -1;
}

///////////////////////////////////////////////////////////////////////////////
// filterCode
//

int
CBme280::filterCode(int coefficient)
{
  static const int coefficients[5] = { 0, 2, 4, 8, 16 };
  for (int i = 0; i < 5; i++) {
    if (coefficients[i] == coefficient) {
      return i; // BME280_FILTER_COEFF_OFF ... BME280_FILTER_COEFF_16
    }
  }
  return -1;
}

///////////////////////////////////////////////////////////////////////////////
// simWrite
//

void
CBme280::simWrite(uint8_t reg, uint8_t value)
{
  if (BME280_REG_RESET == reg) {
    if (BME280_SOFT_RESET_COMMAND == value) {
      // The control registers are cleared (sleep mode)
      m_simRegs[BME280_REG_CTRL_HUM]  = 0;
      m_simRegs[BME280_REG_CTRL_MEAS] = 0;
      m_simRegs[BME280_REG_CONFIG]    = 0;
      m_simRegs[BME280_REG_STATUS]    = 0;
    }
    return;
  }

  // Read only registers
  if ((BME280_REG_CHIP_ID == reg) || (BME280_REG_STATUS == reg) || (reg >= BME280_REG_DATA) ||
      ((reg >= SIM_REG_CALIB1) && (reg < SIM_REG_CALIB1 + 26)) ||
      ((reg >= SIM_REG_CALIB2) && (reg < SIM_REG_CALIB2 + 7))) {
    return;
  }

  m_simRegs[reg] = value;

  if ((BME280_REG_CTRL_MEAS == reg) && (BME280_POWERMODE_FORCED == (value & 0x03))) {
    simMeasure();
    m_simRegs[BME280_REG_CTRL_MEAS] = value & 0xFC; // Back to sleep
  }
}

///////////////////////////////////////////////////////////////////////////////
// simMeasure
//

void
CBme280::simMeasure(void)
{
  const sim_calib_t &c = g_simCalib;
  uint8_t osT          = (m_simRegs[BME280_REG_CTRL_MEAS] >> 5) & 0x07;
  uint8_t osP          = (m_simRegs[BME280_REG_CTRL_MEAS] >> 2) & 0x07;
  uint8_t osH          = m_simRegs[BME280_REG_CTRL_HUM] & 0x07;

  int32_t tfine    = 0;
  uint32_t adcTemp = simInvert(
    [&](uint32_t a) {
      int32_t tf;
      return simCalcTemperature(c, a, tf);
    },
    m_simTemperature,
    0,
    0xFFFFF,
    true);
  simCalcTemperature(c, adcTemp, tfine);
  uint32_t adcPres =
    simInvert([&](uint32_t a) { return simCalcPressure(c, a, tfine); }, m_simPressure, 0, 0xFFFFF, false);
  uint32_t adcHum = simInvert([&](uint32_t a) { return simCalcHumidity(c, a, tfine); }, m_simHumidity, 0, 0xFFFF, true);

  if (0 == osT) {
    adcTemp = SIM_SKIPPED_20BIT;
  }
  if (0 == osP) {
    adcPres = SIM_SKIPPED_20BIT;
  }
  if (0 == osH) {
    adcHum = SIM_SKIPPED_16BIT;
  }

  m_simRegs[0xF7] = (adcPres >> 12) & 0xFF;
  m_simRegs[0xF8] = (adcPres >> 4) & 0xFF;
  m_simRegs[0xF9] = static_cast<uint8_t>((adcPres & 0x0F) << 4);
  m_simRegs[0xFA] = (adcTemp >> 12) & 0xFF;
  m_simRegs[0xFB] = (adcTemp >> 4) & 0xFF;
  m_simRegs[0xFC] = static_cast<uint8_t>((adcTemp & 0x0F) << 4);
  m_simRegs[0xFD] = (adcHum >> 8) & 0xFF;
  m_simRegs[0xFE] = adcHum & 0xFF;
}
