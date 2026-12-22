# FAQ

## The driver does not start: "No BME280 found"

* Check that I²C is on: `ls /dev/i2c-*` must list devices (see [Install the driver](./install.md#turn-on-i2c)).
* Check the wiring, and that the board has power. `i2cdetect -y 1` (package i2c-tools) must show `76` or `77`.
* A sensor on SPI is not found by itself: list it in `sensors` with its `/dev/spidevB.C`.
* Run the driver with `"debug" : true` and `"console-log-level" : "debug"`: the log tells which buses were looked at.
* List the sensor in `sensors`: a listed sensor is used even if it does not answer at start.

## "Failed to open /dev/i2c-1: Permission denied"

The user that runs the driver is not in the **i2c** group (**spi** for `/dev/spidev*`):

```bash
sudo usermod -aG i2c,spi vscp
```

Then restart the daemon (or log in again).

## "Failed to select address 0x77 on /dev/i2c-1: Device or resource busy"

A kernel driver has the sensor (`dtoverlay=i2c-sensor,bme280` in */boot/firmware/config.txt*). Remove the overlay and reboot.

## "chip id is 0x58, not 0x60: not a BME280 (a BMP280, which has no humidity sensor)"

The BMP280 looks like the BME280, and boards are sometimes sold as one, but it has no humidity sensor. This driver reads the BME280 only. Other chip ids at 0x76 and 0x77 are other sensors: 0x61 a BME680 or BME688 ([vscpl2drv-rpi-bme680](https://github.com/grodansparadis/vscpl2drv-rpi-bme680), [vscpl2drv-rpi-bme688](https://github.com/grodansparadis/vscpl2drv-rpi-bme688)).

## The temperature is too high

The chip and its board warm it a little. Set `temperature-correction` to the difference from a good thermometer next to it. Keep the sensor away from the Raspberry Pi's processor.

## The altitude changes with the weather

The altitude is worked out from the pressure, which changes with the weather. Set `sea-level-pressure` to the current pressure at sea level (from a weather service) for a good value, or turn the altitude off: `"measurements" : { "altitude" : false }`.

## The humidity is 0 or 100 %

The BME280 gives 0-100 %RH. A reading stuck at 100 % is a sensor that has been wet (condensation): it comes back when it dries. Always 0 is a BMP280, which has no humidity sensor (the driver refuses it, see above).

## Can I use two BME280 on one bus?

Yes, with SDO of one low (0x76) and of the other high (0x77). More sensors need more I²C buses, or SPI (one sensor per chip select). With more than one sensor, use a class with room for more sensor indexes, see [Finding the sensors](./configure.md#finding-the-sensors).

## Does it work on other computers than the Raspberry Pi?

Yes, on any Linux computer with I²C (i2c-dev) or SPI (spidev), such as BeagleBone, Orange Pi or Rock Pi boards.

## Where do I find the VSCP level II driver API specification?

[Here](https://grodansparadis.github.io/vscp-doc-spec/#/./vscp_driver_interfaces).

## Which license is used?

The driver code is released under the MIT license. The documentation is licensed under Creative Commons BY 4.0.

[filename](./bottom-copyright.md ':include')
