% VSCPL2DRV-RPI-BME280(1) VSCP Level II driver
% Åke Hedman, Grodans Paradis AB
% December 2026

# NAME

vscpl2drv-rpi-bme280 - VSCP Level II driver for BME280 environmental sensors on I2C or SPI

# SYNOPSIS

**libvscpl2drv-rpi-bme280.so**

A VSCP Level II driver. It is loaded by the VSCP daemon (**vscpd**(8)), VSCP Works or any other program that uses the VSCP Level II driver API, and is configured with the JSON configuration file described below. The path of the configuration file is given to the driver when it is opened (**path-config** in the daemon's driver configuration).

# DESCRIPTION

The driver reads Bosch BME280 environmental sensors connected to an I2C bus (*/dev/i2c-N*) or an SPI bus (*/dev/spidevB.C*) of a Raspberry Pi (32-bit or 64-bit) or any other Linux computer, with Bosch Sensortec's BME280 Sensor API (included in the driver; BSD-3-Clause). Every **interval** seconds it makes a forced mode measurement in each sensor and sends six VSCP measurement events:

| Measurement | Type | Unit | Index |
| --- | --- | --- | --- |
| temperature | 6 temperature | °C (1), or K/°F | 0 |
| humidity | 35 humidity | %RH (0) | 1 |
| pressure | 12 pressure | Pa (0) | 2 |
| sea-level-pressure | 12 pressure | Pa (0) | 3 |
| altitude | 51 altitude | m (0) | 4 |
| dewpoint | 49 dew point | °C (1), or K/°F | 5 |

The sea level pressure is the measured pressure brought down from **height** with the international barometric formula. The altitude is the height that gives the measured pressure when the pressure at sea level is **sea-level-pressure**. The dew point is from the measured temperature and humidity (Magnus formula, b = 17.62, c = 243.12 °C). **temperature-correction** is subtracted from the temperature event only: the humidity is relative to the chip's own temperature, so the dew point uses that.

With **autodetect** on, the driver looks at addresses 0x76 and 0x77 on all I2C buses (or the ones in **autodetect-devices**) when it starts and uses every chip there with the BME280's chip id (0x60; only the chip id is read). A BMP280 (chip id 0x58, no humidity) is not read. SPI sensors are not looked for: list them in **sensors**. Sensors listed in **sensors** are always used, even if they do not answer at the start.

A sensor that stops answering is reported once with CLASS1.ERROR hardware error (class 1, type 13) with the sensor's index, zone and subzone in data bytes 0-2. It is set up again (reset and calibration data) before each later reading until it answers.

The device **simulate:**_°C_,_%RH_,_Pa_ gives a sensor in memory at address 0x76 with those readings: it has the chip's registers and calibration data, so the driver reads and compensates it as a real chip. **simulate:none** is a missing sensor.

# CONFIGURATION

```json
{
    "debug": false,
    "write": false,
    "rx-filter": "0,0,0,-,0,0,0,-",
    "max-queue-size": 32000,
    "interval": 60,
    "vscp-class": 10,
    "coding": "float",
    "temperature-unit": "C",
    "index": 0,
    "zone": 0,
    "subzone": 0,
    "temperature-correction": 0.0,
    "height": 0.0,
    "sea-level-pressure": 101325.0,
    "oversampling-temperature": 2,
    "oversampling-humidity": 2,
    "oversampling-pressure": 2,
    "filter": 0,
    "spi-speed": 1000000,
    "autodetect": true,
    "autodetect-devices": [],
    "report-errors": true,
    "measurements": {
        "temperature": {
            "enable": true,
            "index": 0,
            "guid-id": -1
        },
        "humidity": {
            "enable": true,
            "index": 1,
            "guid-id": -1
        },
        "pressure": {
            "enable": true,
            "index": 2,
            "guid-id": -1
        },
        "sea-level-pressure": {
            "enable": true,
            "index": 3,
            "guid-id": -1
        },
        "altitude": {
            "enable": true,
            "index": 4,
            "guid-id": -1
        },
        "dewpoint": {
            "enable": true,
            "index": 5,
            "guid-id": -1
        }
    },
    "sensors": [],
    "logging": {
        "console-enable-log": false,
        "console-log-level": "info",
        "console-pattern": "[vscpl2drv-rpi-bme280 %c] [%^%l%$] %v",
        "file-enable-log": true,
        "file-log-level": "info",
        "file-pattern": "[vscpl2drv-rpi-bme280 %c] [%^%l%$] %v",
        "file-path": "/var/log/vscp/vscpl2drv-rpi-bme280.log",
        "file-max-size": 5242880,
        "file-max-files": 7
    }
}
```

**interval**
:   Seconds between the readings (at least 1). Default 60.

**vscp-class**
:   Class of the measurement events: 10 CLASS1.MEASUREMENT (default), 60 CLASS1.MEASUREMENT64, 65 CLASS1.MEASUREZONE, 70 CLASS1.MEASUREMENT32, 1040 CLASS2.MEASUREMENT_STR or 1060 CLASS2.MEASUREMENT_FLOAT.

**coding**
:   Data coding of CLASS1.MEASUREMENT: **float** (default), **string** or **normalized**.

**temperature-unit**
:   Unit of the temperature and dew point: **C** (default), **K** or **F**.

**index**, **zone**, **subzone**
:   Zone and subzone of the events, and a sensor index added to the index of each measurement. Default 0. Each sensor that is found gets the first free index from **index** in steps of 8 (0, 8, 16, ...). CLASS1.MEASUREMENT has room for sensor index 0-7 only: with more than one sensor use another class, **guid-id** or separate drivers.

**temperature-correction**
:   Subtracted from the temperature, in °C. Default 0.

**height**
:   Height of the sensor above sea level, in m, for the sea level pressure. Default 0.

**sea-level-pressure**
:   Pressure at sea level, in Pa, for the altitude. Default 101325 (the standard atmosphere). Set it to the current sea level pressure (from a weather service) for a good altitude.

**measurements**
:   For each of **temperature**, **humidity**, **pressure**, **sea-level-pressure**, **altitude** and **dewpoint**: **enable** (send it, default true; *false* alone is short for { "enable" : false }), **index** (its sensor index, defaults in the table above) and **guid-id** (-1, the default: the event has the driver's GUID; 0-65535: the two last bytes of the GUID are set to it, MSB first, so each measurement can have its own GUID).

**oversampling-temperature**, **oversampling-humidity**, **oversampling-pressure**
:   Oversampling: 0 (the value is not measured; the temperature is then measured x1, since the pressure and humidity are compensated with it, but not sent), 1, 2, 4, 8 or 16. More gives less noise and a longer measurement. Default 2 for all three.

**filter**
:   IIR filter coefficient of temperature and pressure: 0 (off, the default), 2, 4, 8 or 16.

**spi-speed**
:   SPI clock in Hz. Default 1000000.

**autodetect**
:   Look for sensors when the driver starts. Default true.

**autodetect-devices**
:   The I2C buses to look at. Empty (default): all */dev/i2c-\**.

**report-errors**
:   Send CLASS1.ERROR when a sensor stops answering. Default true.

**sensors**
:   Sensors that are always used. Each has **device** (the I2C bus or the SPI device), and optionally **address** (0x76, the default, with SDO low, or 0x77 with it high; a number or a string such as "0x77"; not used with SPI), **name**, **enable**, **index**, **zone**, **subzone**, **temperature-correction**, **height**, **sea-level-pressure** and **measurements** (only the measurements and settings given replace the driver's).

**debug**
:   Log every reading. Default false.

**rx-filter**, **max-queue-size**, **write**
:   As for all VSCP Level II drivers. The driver does not act on events from the host.

**logging**
:   Console and rotating file logging: **console-enable-log**, **console-log-level**, **console-pattern**, **file-enable-log**, **file-log-level**, **file-pattern**, **file-path**, **file-max-size**, **file-max-files**. Levels: off, critical, error, warn, info, debug, trace.

# EXAMPLES

A sensor on the Raspberry Pi's I2C bus 1 at 0x77, at 420 m, reported every five minutes as CLASS2.MEASUREMENT_FLOAT in zone 2, without the altitude:

    "interval" : 300, "vscp-class" : 1060, "autodetect" : false,
    "sensors" : [ { "device" : "/dev/i2c-1", "address" : "0x77", "name" : "garden",
                    "zone" : 2, "height" : 420, "measurements" : { "altitude" : false } } ]

A sensor on SPI bus 0, chip select 0:

    "sensors" : [ { "device" : "/dev/spidev0.0" } ]

# FILES

*/var/lib/vscp/drivers/level2/libvscpl2drv-rpi-bme280.so*
:   The driver.

*/usr/local/share/vscpl2drv-rpi-bme280/bme280.json*
:   Sample configuration.

*/dev/i2c-1*
:   The I2C bus on pins 3 (SDA) and 5 (SCL) of a Raspberry Pi (enable I2C with **raspi-config**).

*/dev/spidev0.0*
:   SPI bus 0 with chip select 0 (pins 19 MOSI, 21 MISO, 23 SCLK, 24 CE0) of a Raspberry Pi (enable SPI with **raspi-config**).

# SEE ALSO

**vscpd**(8), **vscpl2drv-rpi-bme680**(1), **vscpl2drv-rpi-bmp5**(1), **vscpl2drv-rpi-bh1750**(1)

The source code and the full documentation: <https://github.com/grodansparadis/vscpl2drv-rpi-bme280> and <https://grodansparadis.github.io/vscpl2drv-rpi-bme280>

The VSCP specification: <https://grodansparadis.github.io/vscp-doc-spec>

# COPYRIGHT

Copyright 2000-2026 Åke Hedman, Grodans Paradis AB. See the LICENSE file of the driver.
