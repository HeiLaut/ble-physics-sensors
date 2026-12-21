# BLE Sensors for Physics Classes

* [Goal](#goal)
* [Getting Started](#start)
* [Microcontroller and Sensors](#sensors)
   * [Force Sensor](#force)
   * [ToF Distance Sensor](#tof)
   * [Light Gate](#gate)
   * [Magnetometer](#magnet)
   * [DC Multimeter](#multimeter)
   * [Barometer](#barometer)
   * [More Projects](#more)
* [3D-Printed Cases](#cases)
* [License](#license)

## Goal <a name="goal"></a>

The goal is to provide **easy-to-use**, affordable sensor boxes for digital data acquisition, suitable both for student experiments and for teacher demonstrations in physics lessons.

Each box can be assembled for less than €20.

Feedback and suggestions for improving the 3D files or the Arduino code are welcome.

## Getting Started <a name="start"></a>

1. **Print the case:** The STL and OpenSCAD files are in the `3dp-Files` (or similarly named) folder of each sensor.
2. **Flash the sketch:** Open the sketch from the sensor's `Arduino` folder in the Arduino IDE, install the ESP32 board package, the [phyphoxBLE](https://github.com/phyphox/phyphox-arduino) library and the sensor libraries included at the top of the sketch, then upload it to the board.
3. **Connect with phyphox:** Turn on the box, tap **+** in the phyphox app, choose the option to add an experiment for a Bluetooth device, and select your box. The experiment is loaded from the box.

## Microcontroller and Sensors <a name="sensors"></a>

All boxes are equipped with an ESP32, enabling them to communicate via BLE (Bluetooth Low Energy) or a serial connection. Measurements are displayed and recorded with the free [phyphox](https://phyphox.org) app.

I use the LOLIN32 Lite development board because it is widely available, inexpensive, and has a built-in battery connector.

Most sensors use the I²C interface to communicate with the ESP32.

### Force Sensor <a name="force"></a>
<img src="Force%20Sensor/Pictures/Sensor.jpg" width="300">
<img src="Force%20Sensor/Pictures/phyphox.jpg" width="150">

Sensor:

Load cell and HX711 amplifier

### ToF Distance Sensor <a name="tof"></a>
<img src="Laser%20Distance%20Sensor/Pictures/Sensor.jpg" width="300">
<img src="Laser%20Distance%20Sensor/Pictures/phyphox.jpg" width="150">

Sensor:

VL53L0X

or

VL53L1X

[Assembly instructions: see wiki](https://github.com/HeiLaut/ble-physics-sensors/wiki/Laser-Distance)

### Light Gate <a name="gate"></a>
<img src="Light%20Gate/Pictures/Sensor.jpg" width="300">
<img src="Light%20Gate/Pictures/phyphox.jpg" width="150">

Sensor:

Adafruit IR break beam sensor

or (cheaper)

modified LM393 light gate / speed sensor module

### Magnetometer <a name="magnet"></a>
<img src="Magnetometer/Pictures/Sensor.jpg" width="300">
<img src="Magnetometer/Pictures/phyphox.jpg" width="150">

Sensor:

LIS2MDL

or

MLX90393

or

GY-271 (low range)

### DC Multimeter <a name="multimeter"></a>
<img src="Multimeter/Pictures/Sensor.jpg" width="300">
<img src="Multimeter/Pictures/phyphox.jpg" width="150">

Sensor:

INA219

and (optional)

ADS1115

Example videos:

I–V characteristic curve of a diode: https://youtu.be/DQ5L0hsJfBA

I–V characteristic curve of a resistor: https://youtu.be/PSxBtcULFwU

Charging and discharging a capacitor: https://youtube.com/shorts/HkM0g7PQ94s

### Barometer <a name="barometer"></a>
<img src="Pressure%20Sensor/Pictures/Sensor.jpg" width="300">
<img src="Pressure%20Sensor/Pictures/phyphox.jpg" width="150">

Sensor:

BMP180 barometer and thermometer module

### More Projects <a name="more"></a>

| Project | Sensor |
|---|---|
| [Ultrasonic Distance Sensor](Ultrasonic%20Distance%20Sensor) | HC-SR04 |
| [Temperature Sensor](Temperature%20Sensor) | DS18B20 |
| [Air Quality Sensor](Airquality) | ENS160 and AHTx0 |
| [Infrared Reflection Sensor](Infrared%20Reflection%20Sensor) | TCRT5000 |
| [Scale](scale) | load cell (case only, [sketch](Force%20Sensor/Arduino/load_cell_esp_phyphox_oled_waage)) |
| [Measuring Cart](Messwagen) | encoder wheel with light gate |

## 3D-Printed Cases <a name="cases"></a>

The STL files can be printed directly. To modify a case, you need [OpenSCAD](https://openscad.org). Many cases also need:

* the [BOSL2](https://github.com/BelfrySCAD/BOSL2) library
* the [CASE](CASE) folder of this repository (`Case2.scad`, `oled_case.scad`)

Copy both to your OpenSCAD libraries folder, so that `include<CASE/Case2.scad>` works.

## License <a name="license"></a>

This project is released under the [MIT License](LICENSE). Individual files may state a different license in their header, for example `CASE/Case2.scad` (CC BY-SA 4.0).
