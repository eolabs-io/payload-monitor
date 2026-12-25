# Tag legend

Every measurement and device on the payload monitor has one tag, used in the code, the
log, the console and drawings.

![Instrument tags and wiring designators](legend.svg)

## Instruments

Letter codes follow ANSI/ISA-5.1. On a drawing each is a plain circle, meaning
a separate instrument mounted in the field.

| Tag | Name | Unit | Part | On |
|---|---|---|---|---|
| `TT-101` | Board Temperature Transmitter | °C | P3T1755 | `A1` |
| `TT-102` | Air Temperature Transmitter | °C | BME280 | `A2` |
| `PT-103` | Air Pressure Transmitter | bar | BME280 | `A2` |
| `MT-104` | Moisture / Humidity Transmitter | %RH | BME280 | `A2` |
| `VT-105` | Acceleration Transmitter, X Y Z | m/s² | ISM330DHCX | `A3` |
| `ST-106` | Rotation Speed Transmitter, X Y Z | deg/s | ISM330DHCX | `A3` |
| `XT-107` | Magnetic Field Transmitter, X Y Z | µT | MMC5983MA | `A3` |
| `UR-108` | Multivariable Recorder | | Qwiic OpenLog | `A4` |
| `AT-109` | Light Spectrum Transmitter, 13 bands | counts | TCS3448 | `A5` |
| `ET-110` | RW612 Supply Voltage Transmitter | V | INA228 | `A6` |
| `IT-111` | RW612 Supply Current Transmitter | A | INA228 | `A6` |
| `JT-112` | RW612 Power Transmitter | W | INA228 | `A6` |

`PT-103` is absolute pressure of the surrounding air.

`AT-109` has 12 bands named by the wavelength they see best, from `407nm`
(violet) to `855nm` (near infrared), and `clear`, which is all visible light.
**Counts are not a metric unit.** The maker gives no conversion to one that
holds for every kind of light, so use them to compare the same band over time,
not one band with another. They are scaled as if every measurement used the same
settings (128x gain for 50 ms).

`IT-111` and `JT-112` are averages since the previous reading, so short bursts
such as Wi-Fi sending are counted. `ET-110` is the voltage at that moment. They
cover the RW612 chip only, including its radio, not the rest of the board.

## Reading a tag

`VT-105X` is **V** (what), **T** (does what), **105** (which one), **X** (axis).

| First letter | Measures |
|---|---|
| `A` | Analysis, here the colours in light |
| `E` | Voltage |
| `I` | Current |
| `J` | Power |
| `M` | Moisture / humidity (our choice; ISA leaves it to the user) |
| `P` | Pressure |
| `S` | Speed, here rotation |
| `T` | Temperature |
| `U` | Several variables |
| `V` | Vibration or motion, here acceleration |
| `X` | Not classified by ISA, here magnetic field |

| Second letter | Does |
|---|---|
| `T` | Transmitter: measures and sends the value |
| `R` | Recorder: stores values |

## Wiring designators

These name the physical part on a wiring drawing, following IEEE 315, where `A`
is an assembly.

| Designator | Assembly | I2C address |
|---|---|---|
| `A1` | NXP FRDM-RW612 | `0x48` for `TT-101` |
| `A2` | SparkFun SEN-15440 | `0x77` |
| `A3` | SparkFun SEN-19895 | `0x6B` for `VT-105` and `ST-106`, `0x30` for `XT-107` |
| `A4` | SparkFun DEV-15164 | `0x2A` |
| `A5` | Adafruit 6525 | `0x59` |
| `A6` | Adafruit 5832, also wired across `JP9` on `A1` | `0x40` |

`MT` here always means Moisture / Humidity Transmitter. IEEE 315 also uses `MT`
for a measuring transducer; we do not.

ISO 1219 covers hydraulic and pneumatic circuits. The payload monitor has none, so no ISO
1219 codes are used.

## Rules

- A tag belongs to the job, not the part: a replacement part keeps the tag.
- Numbers are never reused. The next free number is 113.
- Units are metric and appear in the log's column names, such as `PT-103_bar`.
- In code, classes are named after parts and values after tags, without the
  dash. The class for the BME280 is `Bme280`, and what it measures goes in
  `Sample` as `tt102_millicelsius`, `pt103_pascals` and `mt104_millipercent`.
