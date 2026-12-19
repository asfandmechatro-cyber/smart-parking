# Smart Parking System: Project Report

**Air University, Mechatronics and ICT project**
**Team:** Asfand Amir (testing), Muhammad Zain Adil (software), Ali Shahram (hardware)

## 1. Abstract

This project is a small automatic parking lot built around an ESP32-S3. Six infrared (IR) sensors detect cars in four parking bays and on both sides of an entry gate.
A servo barrier opens only when a bay is free and closes after the car has passed. A 16x2 LCD shows the free bays, and the same information, plus gate control and bay reservations, is available on a website served by the board over Wi-Fi.

## 2. Problem

Drivers cannot tell whether a lot has room until they reach it, and a gate that is always open or always closed does not manage the lot. The aim was a low-cost system that senses occupancy, controls the gate by itself and shares the status with drivers.

## 3. Objectives

1. Detect whether each of four bays is occupied.
2. Open the gate for an arriving car only when a bay is free, and close it after the car has passed.
3. Show the number of free bays on an LCD.
4. Show live status and control the gate from a website on the same Wi-Fi.
5. Let a driver reserve a bay, and show reserved bays as full.
6. Keep the parking logic working when Wi-Fi is unavailable.

## 4. System design

```
 IR before gate --\                       /-- LCD 16x2 (I2C)
 IR after gate  ---\                     /
 IR bay 1..4    ----> ESP32-S3 (logic) ----- SG90 servo (gate)
                          |
                       Wi-Fi web server --> website (status, gate, reserve)
```

### 4.1 Hardware

| Part | Pin | Purpose |
|---|---|---|
| ESP32-S3 N16R8 | | Controller and web server |
| IR sensor (before gate) | GPIO 10 | Detects an arriving car |
| IR sensor (after gate) | GPIO 3 | Detects the car passing the gate |
| IR sensors (bays 1 to 4) | GPIO 4, 6, 18, 15 | Bay occupancy |
| SG90 servo | GPIO 13 (signal) | Gate barrier |
| 16x2 LCD with I2C backpack | SDA GPIO 11, SCL GPIO 12, address 0x27 | Free-bay display |

The servo is driven by 50 Hz PWM from the ESP32 LEDC peripheral (14-bit resolution), with pulse widths between 1000 and 2000 microseconds for closed and open.

### 4.2 Firmware logic

- **Entry:** when the sensor before the gate sees a car and at least one bay is free, the gate opens. If the lot is full, the gate stays closed and the LCD says "Sorry, lot full".
- **Passing:** after the car reaches the second sensor and both gate sensors are clear, the gate closes after one second. If the car never reaches the second sensor, the gate closes after 15 seconds.
- **Leaving:** a car arriving from the parking side opens the gate in the same way, and the gate always opens for exits.
- **Free bays:** a bay counts as full if a car is detected **or** it is reserved. Reservations clear when the car leaves.
- **LCD:** shows "Free slots: n/4" (or "PARKING FULL") and a per-bay line such as `1:- 2:X 3:X 4:-`, plus short messages such as Welcome and Goodbye.
- **Wi-Fi:** station mode with the name and password from `wifi_secrets.h`; if it never connects, parking still works.

### 4.3 Website

The website shows the four bays, the gate state and a booking flow. When it is served by the ESP32 it connects automatically and polls `/status` once a second.
The gate buttons call `/open` and `/close`, and a booking calls `/reserve`. The same page is stored gzip-compressed inside the firmware so the board can serve it without internet.

## 5. Testing and results

These are the checks done on the real board.

| Test | Result |
|---|---|
| Serial test of sensors | Sensors for bays 3 and 4, the sensor after the gate and the sensor before the gate triggered correctly. Sensors for bays 1 and 2 did not trigger during the first 60-second test and need a re-check. |
| Full entry pass | Gate opened at the first sensor and closed after the second; recorded successfully. |
| Servo movement | The arm moved on command in an earlier test. Later tests on a new pin showed only buzzing (see section 6). |
| Website connection | The page connected to the board, showed live status, and Open and Close commands changed the gate state. |
| Reservation | Reserving bay 1 returned the board state `reserved [1,0,0,0]`; reserving it again returned 409; an invalid bay returned 400. Reserved bays show as full. |
| Web latency | About 1.0 s per request before the fix in section 6, about 0.06 s after. |

## 6. Problems and fixes

| Problem | Cause | Fix |
|---|---|---|
| Servo did not move at first | The board's 5 V pin gave no output (the IN-OUT solder pads were open) | Tested from 3V3 for a short check; planned a separate 5 V supply |
| Servo only buzzed | 3V3 cannot supply the SG90's current | Use a separate 5 V supply (for example 4 x AA) with a common ground |
| Gate stopped opening after rewiring | Signal wire was moved to GPIO 13 while the code still used another pin | Firmware and website updated to GPIO 13 |
| Website was slow and sensors lagged | Unread USB serial output blocked the main loop | Serial transmit timeout set to zero; Wi-Fi sleep disabled |
| Wi-Fi did not connect (reason 201) | The PC and chosen network were on 5 GHz, which the ESP32 cannot join | Use a 2.4 GHz network |
| Netlify website could not reach the board | An https page calling an http device is restricted by browsers | Open the board's own address `http://<IP>` on the same Wi-Fi |

## 7. Limitations and future work

- **Servo power:** the gate needs its own 5 V supply. Gate movement with the final supply still needs to be confirmed and the arm re-aligned.
- **Sensors:** bays 1 and 2 need re-testing, and IR sensors can be affected by strong sunlight and dark or reflective cars.
- **LCD:** readability on 3V3 was not confirmed; the contrast screw may need adjusting, or the LCD can run from 5 V with an I2C level shifter.
- **Network:** the website only controls the lot from the same Wi-Fi. Control from anywhere would need a secured cloud relay.
- **Security:** the gate endpoints have no login, so the lot should sit on a trusted network.
- **Ideas:** payments, number-plate recognition, a mobile app, and separate entry and exit gates.

## 8. Conclusion

The project demonstrates a working sense, decide and show loop: sensors detect cars, the ESP32-S3 controls the gate and reservations, and drivers see the result on the LCD and a website. The remaining work is mainly electrical: a proper servo supply and re-checking two bay sensors.
