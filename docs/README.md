# vscpl2drv-rpi-bme280

<img src="images/logo_100.png" alt="VSCP logo" width="100">

**vscpl2drv-rpi-bme280** is a VSCP Level II driver that reads Bosch BME280 environmental sensors on the I²C or SPI bus and sends temperature, humidity, pressure, sea level pressure, altitude and dew point as VSCP measurement events. It does what the [vscp-python-sensor-bme280](https://github.com/grodansparadis/vscp-python-sensor-bme280) script does, as a standard driver of the VSCP daemon.

* Raspberry Pi with 32-bit (armhf) or 64-bit (arm64) Raspberry Pi OS, and any other Linux computer with I²C or SPI.
* Uses the kernel's i2c-dev and spidev interfaces: no wiringPi, pigpio or other library, and no root rights.
* Finds the sensors by itself, at both of the BME280's addresses (0x76 and 0x77) on every I²C bus. SPI sensors are listed in the configuration.
* Six measurements from each reading, each with its own sensor index, and its own GUID if you want: temperature (with a correction), humidity, pressure, pressure at sea level (from the height of the sensor), altitude and dew point.
* Oversampling and IIR filter can be set.
* Reports at the interval you set. Forced mode: the chip sleeps between the readings.
* Any measurement class: CLASS1.MEASUREMENT (float, string or normalized integer), CLASS1.MEASUREMENT32/64, CLASS1.MEASUREZONE, CLASS2.MEASUREMENT_FLOAT or CLASS2.MEASUREMENT_STR.
* A sensor that stops answering is reported with CLASS1.ERROR.

The driver is loaded by the [VSCP daemon](https://github.com/grodansparadis/vscp), [VSCP Works](https://github.com/grodansparadis/vscp-works-qt) or any other program that uses the [VSCP Level II driver API](https://grodansparadis.github.io/vscp-doc-spec/#/./vscp_driver_interfaces).

* Driver version: ${/var/driver-name} ${/var/document-version}
* Document created: ${/var/creation-time}
* Source code: [GitHub](https://github.com/grodansparadis/vscpl2drv-rpi-bme280)
* Manual as PDF: [vscpl2drv-rpi-bme280.pdf](https://github.com/grodansparadis/vscpl2drv-rpi-bme280/releases/download/docs-latest/vscpl2drv-rpi-bme280.pdf)

## The BME280

The Bosch BME280 measures temperature (−40 to 85 °C), relative humidity (0-100 %) and pressure (300-1100 hPa). It is read over I²C at address 0x76 or 0x77, chosen with its SDO pin, or over SPI. Each chip has its own calibration data. The driver reads the chip with [Bosch Sensortec's BME280 Sensor API](https://github.com/boschsensortec/BME280_SensorAPI), Bosch's own driver, which uses the calibration data to compensate the readings. The BMP280 looks the same but has no humidity sensor (chip id 0x58): the driver does not read it. Boards with the sensor, a regulator and pull-up resistors are made by Adafruit, Pimoroni, SparkFun and many others.

[filename](./bottom-copyright.md ':include')
