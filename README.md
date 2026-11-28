# Smart Umbrella

A voice-controlled, weather-responsive umbrella built on an Arduino UNO. It opens automatically when it detects rain, opens or closes on a spoken command, and acts as a sunshade when it gets hot. Everything runs offline: no internet, cloud or phone app is needed.

![Prototype](docs/prototype-top-view.jpg)

## Features

- **Rain detection:** the YL-83 sensor opens the canopy automatically.
- **Offline voice control:** the VC-02 module understands "open" and "close" commands without Wi-Fi.
- **Temperature sunshade:** the DHT11 opens the canopy above 38 °C and closes it below.
- **Safety lockout:** if the motor runs for 20 s without hitting a limit switch, the system stops and the red LED blinks until reset.

## How it decides what to do

| Priority | Input | Action |
|---|---|---|
| 1 | Rain sensor | Open canopy (overrides everything else) |
| 2 | Voice command | Open or close on request |
| 3 | Temperature | Open above 38 °C, close below |

Limit switches stop the motor at the fully open and fully closed positions.

## Hardware

| Part | Purpose |
|---|---|
| Arduino UNO R3 | Main controller |
| YL-83 rain sensor | Detects rain |
| DHT11 | Temperature |
| VC-02 (Ai-Thinker) | Offline speech recognition |
| L298N | Motor driver |
| DC geared motor + pulley | Opens and closes the canopy |
| 2 × limit switches | Open and close end stops |
| Red LED + 200 Ω resistor | Error indicator |

### Pin connections

| Component | Arduino pin |
|---|---|
| YL-83 rain sensor (digital out) | D2 |
| Upper (open) limit switch | D3 |
| Lower (close) limit switch | D6 |
| L298N IN1 / IN2 | D4 / D5 |
| Red LED | D7 |
| DHT11 data | A3 |
| VC-02 (SoftwareSerial RX / TX) | D10 / D11 |

![Wiring schematic](docs/wiring-schematic.png)

More diagrams are in [`docs/`](docs/).

## Build and upload

1. Install the [Arduino IDE](https://www.arduino.cc/en/software).
2. Open **Library Manager** and install **DHT sensor library** by Adafruit (accept the *Adafruit Unified Sensor* dependency).
3. Open `firmware/smart_umbrella/smart_umbrella.ino`.
4. Select **Tools → Board → Arduino UNO** and the correct COM port.
5. Click **Upload**, then open the Serial Monitor at **9600 baud** to see status messages.

## Voice commands

The VC-02 sends a two-byte frame to the Arduino:

| Command | Bytes |
|---|---|
| Open umbrella | `0xA1 0x90` |
| Close umbrella | `0xA1 0x45` |

## Authors

Prajwal Gupta and Eric Jude, built as a B.Sc. IT Community Engagement Project.

## License

MIT, see [LICENSE](LICENSE).
