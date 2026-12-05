# 🌸 PeriodCare – Smarter Menstrual Hygiene Infrastructure

**Two Bins. One Smart Monitoring System.**

PeriodCare is an IoT-based menstrual hygiene management system designed to improve sanitary pad availability and menstrual waste disposal in institutional washrooms.

The system integrates a **Smart Pad Stock Box** and an **Automatic Smart Disposal Bin** using a single ESP32 microcontroller. It provides real-time monitoring through an ESP32-hosted web dashboard, reducing dependence on manual inspection and helping institutions manage menstrual hygiene infrastructure more efficiently.

## Problem Statement

Many institutional washrooms face challenges such as:
- Lack of regular monitoring of sanitary pad availability.
- Delayed replenishment of sanitary products.
- Manual checking of menstrual waste bins.
- Delayed waste collection.
- Lack of centralized monitoring and tracking.

PeriodCare aims to address these challenges through affordable sensor-based monitoring and automation.

## Proposed Solution

PeriodCare consists of three integrated modules:

### 1. Smart Pad Stock Box
- Uses a 5 kg load cell and HX711 amplifier.
- Measures the weight of the sanitary pad stock.
- Estimates the remaining number of pads using average pad weight.
- Displays pad quantity and stock status.
- Provides tare and calibration functionality.
- Generates a low-stock indication.

### 2. Smart Disposal Bin
- Uses an ultrasonic sensor to estimate waste-bin fill level.
- Uses a second ultrasonic sensor to detect approaching users.
- Automatically opens and closes the lid using a servo motor.
- Displays bin-fill percentage and sensor distance.
- Provides empty and full calibration settings.

### 3. Integrated IoT Dashboard
- Hosted directly on the ESP32.
- Displays estimated pad stock and measured weight.
- Shows real-time dustbin fill percentage.
- Displays person-detection distance and lid status.
- Provides calibration and configuration controls.
- Includes simple history graphs for monitoring.

## Technologies Used

- **Microcontroller:** ESP32
- **Programming Language:** C++ (Arduino Framework)
- **Development Environment:** VS Code + PlatformIO
- **Load Measurement:** 5 kg Load Cell + HX711
- **Distance Measurement:** Ultrasonic Sensors
- **Automation:** Servo Motor
- **Communication:** Wi-Fi
- **Dashboard:** HTML, CSS, JavaScript
- **Data Storage:** ESP32 Preferences (Non-volatile Flash)
- **Web Server:** ESP32 WebServer Library

## Hardware Components

| Component | Purpose |
|---|---|
| ESP32 | Main controller |
| 5 kg Load Cell | Pad stock weight measurement |
| HX711 Module | Load cell signal amplification |
| Ultrasonic Sensor 1 | Waste-bin fill monitoring |
| Ultrasonic Sensor 2 | Person detection |
| Servo Motor | Automatic dustbin lid operation |
| 5V Power Supply | Servo power |
| Jumper Wires | Circuit connections |

## ESP32 Pin Configuration

| Component | ESP32 GPIO |
|---|---|
| HX711 DT | GPIO 21 |
| HX711 SCK | GPIO 19 |
| Trash Sensor TRIG | GPIO 26 |
| Trash Sensor ECHO | GPIO 27 |
| Person Sensor TRIG | GPIO 32 |
| Person Sensor ECHO | GPIO 33 |
| Servo Signal | GPIO 18 |

**Important:** Use voltage dividers or suitable level shifters on ultrasonic ECHO pins to protect the ESP32. Power the servo using a separate regulated 5V supply and connect the grounds together.

## Dashboard Features

The dashboard provides:
- Live pad stock estimation.
- Load cell weight readings.
- Low-stock alerts.
- Dustbin fill-level monitoring.
- Automatic lid status.
- Person detection readings.
- Pad box tare and calibration.
- Dustbin empty/full calibration.
- Adjustable pad weight and box capacity.
- Configurable detection distance and lid-open duration.

## Working Principle

1. The load cell measures the weight of the sanitary pads.
2. The ESP32 processes the weight using the HX711 module.
3. The remaining pad quantity is estimated using the configured average pad weight.
4. The ultrasonic sensor monitors the waste-bin level.
5. Another ultrasonic sensor detects an approaching user.
6. The ESP32 activates the servo motor to open the bin lid.
7. The lid automatically closes after the configured duration.
8. All monitoring information is displayed on the integrated web dashboard.

## Innovation and Novelty

- **Dual-function integration:** Combines sanitary pad stock monitoring and menstrual waste-bin monitoring.
- **Weight-based stock estimation:** Estimates pad quantity without manually counting individual pads.
- **Contactless disposal:** Provides automatic servo-operated bin access.
- **Centralized monitoring:** Integrates both modules into one ESP32-hosted dashboard.
- **Modular architecture:** Supports further improvements and institutional deployment.

## Current Prototype Status

The current prototype includes:
- ESP32 controlling both modules.
- Load cell and HX711 integration.
- Ultrasonic-based person detection.
- Ultrasonic waste-level monitoring.
- Servo-controlled automatic lid.
- Integrated web dashboard.
- Calibration and configuration options.

Further validation is required for long-term sensor accuracy, mechanical reliability, enclosure protection, and institutional deployment.

## Future Scope

- Cloud connectivity and remote monitoring.
- Mobile application integration.
- Remote low-stock and bin-full notifications.
- Improved waterproof and moisture-resistant enclosure.
- Enhanced sensor accuracy and reliability.
- Institutional pilot deployment.
- Expansion to schools, colleges, hostels, offices, and public facilities.

## Expected Impact

PeriodCare aims to:
- Improve visibility of sanitary pad availability.
- Support timely replenishment.
- Improve menstrual waste management.
- Reduce dependence on manual inspection.
- Help institutions organize washroom maintenance.
- Promote smarter and more accessible menstrual hygiene infrastructure.

## Project Information

**Project Name:** PeriodCare – Smarter Menstrual Hygiene Infrastructure  
**Presented By:** Anwesha Rath  
**Institution:** Odisha University of Technology and Research  
**Branch:** Electrical Engineering  
**Event:** Menstrual Health Innovation Hackathon  
**Theme:** IoT Innovations in Menstrual Health (ITIMH)  
**Presentation:** ReFlow 2026

## Vision

To make menstrual hygiene infrastructure smarter, more accessible, and easier to manage through affordable sensor-based monitoring and automation.

---

**PeriodCare – Two Bins. One Smart Monitoring System.** 🌸
