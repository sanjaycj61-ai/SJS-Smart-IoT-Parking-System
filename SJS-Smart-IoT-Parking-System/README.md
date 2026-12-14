# SJS Labs – Smart IoT Parking System

ESP32-based parking management prototype using RFID access, vehicle/slot sensing, servo-operated gates and a Wi-Fi dashboard.

> Developed under **SJS Labs | Projects & Innovation**. This repository documents a prototype project.

## Features
- RFID RC522 card reading for registered-user identification.
- Entry and exit IR sensors detect vehicles.
- Four IR slot sensors monitor P1, P2, N1 and N2.
- Servo motor operates the entry/exit gate.
- Web dashboard presents parking status and system messages.
- Firmware includes parking duration/charge logic and flame-sensor emergency indication.

## Hardware / Components
- ESP32 Dev Module
- MFRC522 RFID reader
- Entry and exit IR sensors
- Four parking-slot IR sensors
- Servo motor
- Flame sensor
- DHT sensor as present in firmware
- Suitable regulated power supply

## Software / Technologies
- Arduino C++
- ESP32 Wi-Fi
- WebServer
- MFRC522
- ESP32Servo
- SPI
- DHT

## Repository contents
See the source folders for firmware and server code. `docs/` contains supplied diagrams or documentation where available.

## Setup
1. Open `src/smart_parking_complete_final.ino` in Arduino IDE.
2. Copy `src/secrets.example.h` to `src/secrets.h` and enter your Wi-Fi credentials. Do not commit `secrets.h`.
3. Install the libraries used by the sketch: MFRC522, ESP32Servo and DHT sensor library.
4. Verify the pin assignments in the source against your actual wiring and board.
5. Upload to ESP32, open Serial Monitor and connect to the dashboard using the address printed by the firmware.
6. Use the included block diagram and flowchart as design references; verify any differences against the actual assembled circuit.

## Safety, security and limitations
This repository includes the supplied firmware and diagrams. The firmware pin assignments are authoritative for the code; do not assume every label in a diagram matches without checking. The supplied sketch includes demonstration access/charge logic: review RFID UID handling, payment confirmation and gate safety before real deployment. A prototype flame sensor is not a certified fire alarm. Use a suitable external supply for the servo and share ground correctly.

- Remove or keep private all real credentials, tokens, private network addresses and personal data.
- Verify wiring, voltage levels and actuator behavior before powering the complete prototype.
- This project is an educational / demonstration prototype, not a certified safety system.

## Author
**SJS Labs – Projects & Innovation**
