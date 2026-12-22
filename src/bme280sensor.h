// bme280sensor.h:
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
//  The BME280 chip layer: Bosch Sensortec's BME280 Sensor API on an I2C bus,
//  an SPI device or a simulated sensor (for tests without hardware).
//

#if !defined(VSCP_BME280SENSOR_H__INCLUDED_)
#define VSCP_BME280SENSOR_H__INCLUDED_

#include <stdint.h>
#include <string>

#include "bme280.h"

#include "i2c.h"
#include "spi.h"

// Device name of a simulated sensor: "simulate:<°C>,<%RH>,<Pa>" or
// "simulate:none"
#define BME280_SIMULATE "simulate:"

// SPI devices start with this
#define BME280_SPIDEV "/dev/spidev"

// The I2C addresses (SDO low, SDO high)
#define BME280_ADDRESS_LOW  BME280_I2C_ADDR_PRIM
#define BME280_ADDRESS_HIGH BME280_I2C_ADDR_SEC

// The chip id of a BMP280 (no humidity), which the driver does not read
#define BME280_BMP280_CHIP_ID 0x58

///////////////////////////////////////////////////////////////////////////////
// bme280_settings_t
//
// How the chip measures
//

struct bme280_settings_t {
  uint8_t osTemperature; // Oversampling code (BME280_OVERSAMPLING_*): 0 skip, 1 x1, 2 x2, 3 x4, 4 x8, 5 x16
  uint8_t osPressure;    // Oversampling code
  uint8_t osHumidity;    // Oversampling code
  uint8_t filter;        // IIR filter code (BME280_FILTER_COEFF_*, 0-4: off, 2, 4, 8, 16)
};

///////////////////////////////////////////////////////////////////////////////
// bme280_data_t
//
// A compensated measurement
//

struct bme280_data_t {
  bool bTemperature;  // A temperature was measured
  double temperature; // °C
  bool bPressure;     // A pressure was measured
  double pressure;    // Pa
  bool bHumidity;     // A humidity was measured
  double humidity;    // %RH
};

///////////////////////////////////////////////////////////////////////////////
// CBme280
//

class CBme280 {

public:
  CBme280(void);
  ~CBme280(void);

  /*!
    @brief Open the sensor (the bus only: init() talks to the chip)
    @param device The I2C bus (/dev/i2c-N), the SPI device (/dev/spidevB.C)
      or a simulated sensor (it answers at address 0x76)
    @param address The I2C address (0x76 or 0x77), not used with SPI
    @param spiSpeed SPI clock in Hz
    @param errmsg Set to a description of the problem if the open fails
    @return true on success
  */
  bool open(const std::string &device, uint8_t address, uint32_t spiSpeed, std::string &errmsg);

  /*!
    @brief Close the sensor
  */
  void close(void);

  /*!
    @brief Check if the sensor is open
  */
  bool isOpen(void) const { return m_bOpen; }

  /*!
    @brief Check that a BME280 answers (chip id 0x60). Only reads the chip
      id: nothing is written to the device.
    @return true if it does
  */
  bool probe(void);

  /*!
    @brief Check its id, reset the chip and read its calibration data
      (bme280_init)
    @param errmsg Set to a description of the problem if it fails
    @return true on success
  */
  bool init(std::string &errmsg);

  /*!
    @brief Check that init() has been done
  */
  bool isInitialized(void) const { return m_bInitialized; }

  /*!
    @brief Forget the init (the chip must be set up again)
  */
  void setUninitialized(void) { m_bInitialized = false; }

  /*!
    @brief The chip name
  */
  const char *chipName(void) const { return "BME280"; }

  /*!
    @brief Start a forced mode measurement
    @param settings How to measure
    @return true if the chip took the settings
  */
  bool startMeasurement(const bme280_settings_t &settings);

  /*!
    @brief Read the measurement
    @param data The compensated readings
    @param bReady Set to true if the measurement was done (new data)
    @return true if the chip answered
  */
  bool readData(bme280_data_t &data, bool &bReady);

  /*!
    @brief The time a measurement takes, in ms
  */
  static int measurementTime(const bme280_settings_t &settings);

  /*!
    @brief Oversampling register code from a factor (0, 1, 2, 4, 8, 16)
    @return The code, or -1 if the factor is not one of them
  */
  static int oversamplingCode(int factor);

  /*!
    @brief IIR filter register code from a coefficient (0, 2, 4, 8, 16)
    @return The code, or -1 if the coefficient is not one of them
  */
  static int filterCode(int coefficient);

  /*!
    @brief The device name (bus or simulated sensor)
  */
  const std::string &getDevice(void) const { return m_device; }

  /*!
    @brief The I2C address
  */
  uint8_t getAddress(void) const { return m_address; }

  /*!
    @brief True if the sensor is on an SPI bus
  */
  bool isSpi(void) const { return BUS_SPI == m_bus; }

private:
  // The bus functions of the Bosch API (intf_ptr is the CBme280)
  static BME280_INTF_RET_TYPE busRead(uint8_t reg, uint8_t *pdata, uint32_t len, void *intf_ptr);
  static BME280_INTF_RET_TYPE busWrite(uint8_t reg, const uint8_t *pdata, uint32_t len, void *intf_ptr);
  static void busDelay(uint32_t period, void *intf_ptr);

  /*!
    @brief Simulated sensor: a register was written
  */
  void simWrite(uint8_t reg, uint8_t value);

  /*!
    @brief Simulated sensor: make a measurement (fill in the readings)
  */
  void simMeasure(void);

  enum busType { BUS_I2C, BUS_SPI, BUS_SIM };

  std::string m_device;         // Device name
  uint8_t m_address;            // I2C address
  busType m_bus;                // The kind of bus
  CI2c m_i2c;                   // The I2C bus
  CSpi m_spi;                   // The SPI bus
  bool m_bOpen;                 // True when open
  bool m_bInitialized;          // True when the calibration data has been read
  struct bme280_dev m_dev;      // The Bosch API's device
  bme280_settings_t m_settings; // Settings of the last measurement

  // Simulated sensor
  bool m_bSimPresent;      // A simulated sensor answers
  uint8_t m_simRegs[256];  // Its registers
  double m_simTemperature; // °C
  double m_simHumidity;    // %RH
  double m_simPressure;    // Pa
};

#endif // !defined(VSCP_BME280SENSOR_H__INCLUDED_)
