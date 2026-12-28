# Changes in vscpl2drv-rpi-bme680

Every change that goes into a release is listed here, newest release first.
Add each change under **Unreleased** when it is made. When a release is
tagged, rename **Unreleased** to the version and date, and start a new
**Unreleased** section above it.

## Unreleased

- Docs: link to the documentation at the top of the README
- vscp library b77097bc: VSCP event dates read from JSON and XML were one month late, and the legacy JSON key `vscpObId` is read
## v2026.12.2-alpha - 2026-12-22

First alpha: tested with simulated sensors only, not yet on a Raspberry Pi with a real sensor.

- First version of the driver, made from vscpl2drv-rpi-bme680: reads Bosch BME280 environmental sensors on Linux I²C buses and SPI devices (Raspberry Pi 32-bit and 64-bit and other Linux computers) through the kernel's i2c-dev and spidev interfaces, and sends temperature, humidity, pressure, sea level pressure, altitude and dew point as VSCP measurement events (CLASS1.MEASUREMENT float, string or normalized, CLASS1.MEASUREMENT32/64, CLASS1.MEASUREZONE, CLASS2.MEASUREMENT_FLOAT or CLASS2.MEASUREMENT_STR).
- The features of vscp-python-sensor-bme280: temperature correction, height for the sea level pressure, sea level pressure for the altitude, and a sensor index (the same defaults 0-5) and GUID id for each measurement. The script's sea level pressure (height / 8.3 added in Pa), its unused temperature correction, the missing altitude and its dew point (which stopped the script) are done right.
- The chip is read with Bosch Sensortec's BME280 Sensor API bme280_v3.5.1, fetched by CMake (BSD-3-Clause, the license installed with the driver), in forced mode with its floating point compensation. Oversampling and IIR filter can be set; the temperature is always measured, since the pressure and humidity are compensated with it.
- Normalized integer values (CLASS1.MEASUREMENT normalized coding and CLASS1.MEASUREZONE) are coded by the driver, so negative values are right.
- Autodetection: 0x76 and 0x77 on every `/dev/i2c-*` bus (only the chip id is read; a BMP280 is told apart and refused); sensors found get indexes eight apart. Sensors can also be listed (I²C or SPI) with their own settings.
- A sensor that stops answering is reported with CLASS1.ERROR hardware error, and set up again when it answers.
- JSON configuration, spdlog logging, simulated sensors (with the chip's registers and calibration data) for tests without hardware.
- CMake build with the VSCP code, spdlog, nlohmann/json and Bosch's Sensor API fetched by CMake, Debian packages for amd64, arm64 and armhf, and a test with simulated sensors that the CI runs on all three (arm64 and armhf under QEMU).
- docsify manual with a PDF, and a man page.
