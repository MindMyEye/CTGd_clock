# CTGd Clock

An Arduino Nano ATmega328P clock with a 4-digit TM1637 display.

## Wiring

| TM1637 | Arduino Nano |
| --- | --- |
| CLK | D12 |
| DIO | D11 |
| VCC | 5V |
| GND | GND |

## Setting the Time

Open the serial monitor for `/dev/ttyUSB0` at `115200` baud with `Newline` line endings. Enter the time in 24-hour format:

* `HH:MM` — for example, `20:00`
* `HH:MM:SS`
* `HH:MM:SS.mmm`

The Nano confirms the setting with an `OK ...` line. Before the time is set, it displays `----`. The clock tracks time in software and requires resetting after a power loss.

## Building and Uploading

The project is configured for PlatformIO:

```sh
platformio run -e nanoatmega328
platformio run -e nanoatmega328 -t upload

```

The TM1637 dependency is fetched from the official library repository.
