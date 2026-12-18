# STM32 Industrial Firmware Controller

## Project Overview

A fault-tolerant industrial monitoring and control system developed using STM32 NUCLEO-C031C6, Embedded C, STM32 HAL and FreeRTOS.
The system simulates industrial sensor monitoring, fault detection, system health monitoring and status indication.

## Objectives

- Monitor simulated industrial parameters.
- Detect abnormal operating conditions.
- Identify injected system faults.
- Implement modular embedded firmware.
- Demonstrate RTOS-based task management.
- Provide visual and audible fault indication.

## Hardware Platform

- STM32 NUCLEO-C031C6
- Two potentiometers (temperature and vibration simulation)
- Three fault-injection buttons
- Green LED
- Yellow LED
- Red LED
- Buzzer

## Software and Technologies

- Embedded C
- STM32 HAL
- FreeRTOS
- Wokwi Simulator
- UART Diagnostics

## System Architecture

The firmware is organized into separate modules:

- Sensor Monitoring
- Control Task
- Diagnostic Task
- Health Monitoring
- Fault Manager
- State Machine

## Working Principle

1. Simulated sensor inputs are monitored.
2. The firmware evaluates operating conditions.
3. Fault conditions are detected.
4. The system updates its operating state.
5. LEDs and buzzer indicate system status.
6. Diagnostic information can be monitored through UART.

## Simulation

Simulation Platform: Wokwi

## Testing

Refer to Tests/test_cases.md for the test scenarios and observed results.

## Screenshots

Add simulation screenshots in the docs/ folder.

## Future Improvements

- Real industrial sensor integration
- Advanced fault diagnosis
- Industrial communication protocols
- Hardware testing on STM32 development board

## Author

Dharshini PS

Electronics and Communication Engineering

## Disclaimer

This project is developed as an educational simulation and prototype. It is not certified for real industrial safety-critical applications.
