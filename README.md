# ECE 306

Code for ECE 306 (Embedded Systems) at NC State, Fall 2026. Written in C for the MSP430FR2355 microcontroller using Code Composer Studio 12.4.

## Contents

| Folder | Description |
|---|---|
| `HW/HW_1`, `HW/HW_3` | Homework projects |
| `Project_2` | Project 2 |
| `Project_3` | Project 3 |
| `Project_4` | Project 4 |

Each folder is a separate Code Composer Studio project.

## Project 4

Firmware for a small wheeled car. Current state of the code:

- Initializes the ports, clocks, timers, and LCD
- Runs a "while" main loop with a time-based state machine
- Drives both wheels forward or in reverse (`motion.c`)
- Runs a straight-line movement with a start delay and separate left and right motor timing (`shapes.c`)
- Circle movement is a stub and is not implemented yet

## Opening a project

1. In Code Composer Studio, choose **File → Import → CCS Projects**.
2. Browse to one of the project folders and import it.
3. Confirm the target device is MSP430FR2355.

## Author

Camden Leibee
