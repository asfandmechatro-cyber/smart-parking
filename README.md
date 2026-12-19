# Smart Parking (ESP32-S3)

A small parking lot that knows which bays are free and opens the gate for you.
Built at **Air University** as a mechatronics and ICT project.

![Smart Parking poster](poster/smart-parking-poster.png)

Live website demo: https://jugaadlabs.netlify.app/

## What it does

- Six IR sensors watch four parking bays and the two sides of the gate.
- A servo gate opens for an arriving car **only if a bay is free**, and closes after the car has passed.
- A 16x2 LCD shows the number of free bays and which ones are taken.
- The ESP32-S3 serves a website over Wi-Fi with live bay status, gate buttons and slot reservations.
- A reserved bay is shown as **full** on the LCD and the website.
- Parking keeps working even if Wi-Fi never connects.

## Hardware

| Part | Pin / note |
|---|---|
| ESP32-S3 (N16R8 dev board) | Native USB port for programming |
| IR sensor, before the gate | GPIO 10 |
| IR sensor, after the gate (parking side) | GPIO 3 |
| IR sensors, bays 1 to 4 | GPIO 4, 6, 18, 15 |
| SG90 servo (gate) | Signal on GPIO 13 |
| 16x2 LCD with I2C backpack (address 0x27) | SDA GPIO 11, SCL GPIO 12 |

**Power:** the SG90 needs its own 5 V supply (for example 4 x AA). Power from the board's 3V3 pin is too weak and the servo only buzzes.
Join the supply's negative to an ESP32 GND pin, and never connect the supply's positive to the ESP32.
The IR sensors and LCD logic run from 3V3 in this build.

## Build and upload the firmware

1. Install the Arduino IDE and the **esp32** board package (version 3.x).
2. Install the library **LiquidCrystal I2C** by Frank de Brabander.
3. In `firmware/parking_system/`, copy `wifi_secrets.example.h` to `wifi_secrets.h` and type your Wi-Fi name and password.
   The ESP32 only joins **2.4 GHz** networks. `wifi_secrets.h` is ignored by git.
4. Open `parking_system.ino`. Choose **Tools > Board > ESP32S3 Dev Module** and set **USB CDC On Boot** to **Enabled**.
5. Upload. When it connects, the LCD shows "Website address:" and the IP for ten seconds.
6. On a device on the same Wi-Fi, open `http://<that IP>` (or `http://smartpark.local` where mDNS works).

`page.h` is the website from `website/index.html`, gzip-compressed into the firmware, so the board serves it by itself.

## HTTP API

| Request | What it does |
|---|---|
| `GET /` | The website |
| `GET /status` | `{"slots":[0,0,1,0],"reserved":[0,0,0,0],"gate":"CLOSED"}` |
| `POST /reserve?slot=1..4` | Reserve a bay (409 if taken or reserved, 400 for a bad slot) |
| `POST /open` | Hold the gate open until `/close` |
| `POST /open?car=1` | Open for one car, like an arriving car |
| `POST /close` | Close the gate (409 if a car is at a gate sensor) |

## Test the website without the board

```
python tools/mock_board.py
```

Open http://127.0.0.1:8765. The mock answers the same requests as the firmware. Add or remove a car in a bay with http://127.0.0.1:8765/sim?slot=2.

## Repository layout

| Folder | Contents |
|---|---|
| `firmware/` | Arduino sketch for the ESP32-S3 |
| `website/` | The booking and control website |
| `docs/` | Project report |
| `tools/` | `mock_board.py`, a pretend board for testing the website without hardware |
| `poster/` | Project showcase poster (A3, PDF and PNG) |
| `portfolio/` | Portfolio pages for the team |

## Team

| Name | Role |
|---|---|
| Asfand Amir | Testing |
| Muhammad Zain Adil | Software |
| Ali Shahram | Hardware |

## Status

The sensors, gate logic, LCD, website and reservations were tested on the real board.
Known open items are listed in the [report](docs/report.md#limitations-and-future-work).
