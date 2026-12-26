# Smart Field Monitoring

A Deneyap Kart project that measures the soil moisture, air temperature, air humidity and rain of two field parcels and shows them on a web page served by the card itself. It is the graduation project of the TeknoTürk team, made for small farmers who want to see the state of each parcel without walking the field.

The card opens its own Wi-Fi network, so no internet connection is needed. It compares every reading with the range set for that parcel and reports values that are too low, too high or missing. It only informs; it never waters or acts on its own.

## Installation

The quickest way for a Deneyap Kart 1A v2 is the ready-to-load firmware: download `smart-field-monitoring-1a-v2.bin` from the [latest release](https://github.com/Yusseter/smart-field-monitoring/releases/latest) and follow the steps in its notes. It needs no IDE or library.

To build the firmware yourself:

1. Install [Visual Studio Code](https://code.visualstudio.com/) and its PlatformIO IDE extension.
2. Connect the card with a USB cable.
3. Upload the firmware with the environment that matches your card:

| Card | Command |
| --- | --- |
| Deneyap Kart 1A v2 (default) | `pio run -e deneyapkart1Av2 -t upload` |
| Deneyap Kart 1A | `pio run -e deneyapkart1A -t upload` |
| Deneyap Kart | `pio run -e deneyapkart -t upload` |

To use the Arduino IDE instead, download [the sketch package](https://yusseter.github.io/smart-field-monitoring/smart-field-monitoring.zip), extract it and open `smart-field-monitoring.ino`. `python scripts/build-sketch.py` builds the same package into `dist/`. The sketch needs the Deneyap Kart board package and the "DHT sensor library for ESPx" library.

## Wiring

| Sensor | Parcel 1 | Parcel 2 |
| --- | --- | --- |
| DHT11 (temperature and humidity) | `D0` | `D1` |
| HW-080 (soil moisture, analog output) | `A0` | `A1` |
| MD-RD raindrops module (analog output) | `A2` | `A3` |

> [!WARNING]
> Power the analog sensors from 3.3 V. An output above 3.3 V can damage the card.

## Usage

1. Connect your phone or computer to the `DeneyapIzleme` network with the password `12345678`.
2. Open `http://192.168.4.1` in the browser. If the phone warns that the network has no internet, stay connected.
3. Use the pencil button next to a measurement to change its range. The card remembers the ranges after a restart.

The serial monitor (115200 baud) prints the network state, the SD card state and the raw sensor values every two seconds.

To try the page without a card, open the [online demo](https://yusseter.github.io/smart-field-monitoring/) or `web/index.html` in a browser. It then runs in test mode.

### Records on the SD Card

When no page has asked the card for data for six seconds, the card writes every measurement to `olcumler.csv` on its microSD card. The next time the page connects, the "Grafik" section lists these records and offers the file for download. The card has no clock, so it learns the time from the page; records of a session in which no page ever connected have no time. The microSD card must be formatted as FAT32. The original Deneyap Kart has no microSD slot, so it does not keep records.

### Test Mode

The "Test modu" button switches the page from the card's readings to simulated ones. Drag the handles on the gauges to change a value, or pick a scenario such as drought, rain or a disconnected sensor, and the page raises the same warnings as with real sensors. The page always states that these values do not come from the card. Open `http://192.168.4.1/?test` to start in this mode.

### Ask Your Field

The online demo has a chat section that answers farming questions in Turkish, using the values on the screen. An AI model writes the answers, so they can be wrong. Questions and values are sent to Cloudflare Workers AI. The chat is hidden on the card's own page, because the card's network has no internet connection.

## Configuration

`src/config.h` holds the network name and password, the pins, the measurement interval, the SD card settings and the sensor calibration. To calibrate a sensor, write the raw values the serial monitor shows when it is completely dry and completely wet.

## Project Structure

- `src/`: firmware, settings and the alarm logic
- `web/`: the web page embedded in the firmware
- `chat/`: the Cloudflare Worker behind the chat, deployed with `npx wrangler deploy` from that folder
- `scripts/`: the Arduino IDE package builder
- `test/`: tests of the alarm logic, run with `pio test -e native`
