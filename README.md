# ECE 306 — Autonomous Car

Coursework and final firmware for **ECE 306: Introduction to Embedded Systems** at **NC State University, Fall 2026**.

The projects are written in **C** for the **MSP430FR2355** using **Code Composer Studio (CCS) 12.4**. They progress from LCD and motor control to sensor-based line following and Wi-Fi-controlled vehicle operation.

**Start with [Final Project](<Final Project/>) for the complete Project 10 implementation.** Earlier assignments are preserved separately as development milestones.

## Features

The final firmware includes:

- Forward, reverse, and pivot movements with independent wheel PWM settings.
- DAC-controlled common motor supply and stopped intervals before motor-direction changes.
- IR detector calibration, tape interception, alignment, and PD line following with line-loss recovery.
- ESP32 Wi-Fi setup, a TCP command server, and queued timed movement commands.
- Autonomous poster-course phases and a commanded exit from circle following.
- LCD status feedback and an immediate motor-stop request through SW1.

## Repository Layout

```text
.
├── Final Project/             # Project 10: complete vehicle firmware
├── Earlier Projects/
│   ├── Project 2/             # LCD and board initialization
│   ├── Project 3/             # Initial motor control
│   ├── Project 4/             # Timed movement and shape routines
│   ├── Project 5/             # Forward/reverse H-bridge control
│   ├── Project 6/             # ADC, IR detection, and line interception
│   ├── Project 7/             # Circle following and timed route completion
│   ├── Project 8/             # UART communication
│   └── Project 9/             # Wi-Fi communication and remote commands
├── Homework/                  # Homework 1, 3, 5, 6, and 8
├── .gitignore
└── README.md
```

Each assignment is an independent CCS project. Some homework folders retain an extra workspace level; use the following import locations:

| Assignment | CCS project directory |
|---|---|
| Final project | `Final Project/` |
| Earlier projects | `Earlier Projects/Project N/`, where N is 2–9 |
| Homework 1 | `Homework/HW 1/` |
| Homework 3 | `Homework/HW 3/` |
| Homework 5 | `Homework/HW 5/HW 5/` |
| Homework 6 | `Homework/HW 6/HW6/` |
| Homework 8 | `Homework/HW 8/HW 8/` |

A CCS project directory contains `.project`, `.cproject`, and `.ccsproject`. It is different from an outer workspace directory containing `.metadata`.

## Requirements

- Code Composer Studio **12.4**, with MSP430 device support.
- TI MSP430 compiler **21.6.1.LTS**, as recorded in the final project's configuration.
- MSP430FR2355 development board and its supported USB debug connection.
- The course control/display and motor-driver hardware, motors, DAC board, and IR emitter/detectors.
- An ESP32 running compatible **ESP-AT firmware** for Wi-Fi features.
- A compatible Wi-Fi network and a TCP client for remote commands.

The included `Compiled/LCD.obj` is a supplied build dependency. **Do not remove it** or assume that every object file in the repository is disposable build output.

## Clone, Import, and Build

```powershell
git clone https://github.com/camdenleibee/ECE-306---Autonomous-Car.git
cd ECE-306---Autonomous-Car
```

1. Open CCS and select a local workspace, preferably outside a cloud-synchronized directory.
2. Select **Project → Import CCS Projects**. Alternatively, use **File → Import → Code Composer Studio → CCS Projects**.
3. Browse to the desired project directory from the table above and select the detected project.
4. Leave **Copy projects into workspace** unchecked if you want CCS edits to update the cloned repository directly.
5. Confirm the target device is **MSP430FR2355** and the required MSP430 compiler is available.
6. Select the project and choose **Project → Build Project**.
7. Connect the board, launch **Debug**, and then **Resume** to run the firmware.

The final folder imports under the CCS project name **Project 10**. Do not import multiple copies with that same project name into one workspace.

## Configure Wi-Fi

In `Final Project/iot.c`:

1. Set `WIFI_USE_HOME` to `1` to select the configurable home-network profile. A value of `0` selects the course-specific campus profile.
2. Replace the home profile's `YOUR_WIFI` and `YOUR_WIFI_PASSWORD` placeholders with your network credentials.
3. Rebuild and flash the firmware.

The ESP32 is configured automatically at startup. The TCP server listens on **port 8080**; use the IP address shown on the LCD.

**Do not commit real Wi-Fi credentials.** The repository copy uses placeholders. Keep credentials in a separate working copy, or adapt the configuration to use an ignored local file before committing changes. The four-digit PIN is not production-grade authentication; keep the car off the public internet.

## Run the Final Project

1. Begin with the wheels lifted or the vehicle in a clear test area.
2. Power the system and follow the LCD calibration prompts. Use **SW2** to capture emitter-off ambient, emitter-on white, and emitter-on black readings.
3. Wait for calibration, the DAC startup ramp, and Wi-Fi setup to complete.
4. Connect a TCP client to the displayed IP address on port **8080**.
5. Send a short timed movement command and confirm the response before attempting longer movements or the autonomous course.
6. Press **SW1** to stop the motors and cancel pending movement requests.

### Basic TCP Commands

Each ASCII command contains `^`, a four-digit PIN, an operation, and a four-digit argument. With an example PIN of **1234**, this requests one second forward:

```text
^1234F1000
```

Use the PIN in `Final Project/Include/commands.h`. End each line with **CR, LF, or CRLF**.

| Operation | Argument | Action |
|---|---|---|
| `F` | `0001`–`9999` | Forward for the specified milliseconds |
| `B` | `0001`–`9999` | Reverse for the specified milliseconds |
| `L` | `0001`–`9999` | Counterclockwise pivot for the specified milliseconds |
| `R` | `0001`–`9999` | Clockwise pivot for the specified milliseconds |
| `S` | `0000` | Stop and clear pending movements |

Send `S` on its own line. Use a TCP client, not a web browser.

For pad-arrival, autonomous-handoff, and circle-exit commands, see `commands.c`, `Include/commands.h`, and `drive.c`.

## Main Source Files

Paths below are relative to `Final Project/`.

| File | Responsibility |
|---|---|
| `main.c` | Hardware initialization and foreground task loop |
| `drive.c` | Timed movement execution and course coordination |
| `movement.c`, `steering.c` | Autonomous route phases, PD following, and recovery |
| `motion.c` | Wheel output control and motor-direction interlocks |
| `sensors.c`, `adc.c` | Detector calibration, normalization, and ADC acquisition |
| `commands.c` | TCP command validation and movement queue |
| `iot.c`, `iot_packets.c` | ESP32 setup and incoming network-data processing |
| `serial.c`, `serial_state_machine.c`, `interrupt_serial.c` | UART transport, PC/ESP32 bridge, and serial interrupts |
| `timers.c`, `interrupt_timers.c`, `project_time.c` | Hardware timer configuration and software timekeeping |

## Configuration and Troubleshooting

- **Wheel speed and timed turns:** adjust `Include/drive_config.h`. Autonomous PD and alignment settings are in `Include/project7_config.h`; shared PWM/DAC constants are in `Include/macros.h`.
- **No project appears during import:** select the inner directory containing `.project` and `.cproject`, not just its surrounding workspace.
- **Build fails after cloning:** check MSP430 device/compiler support and confirm `Compiled/LCD.obj` is present. Older assignments may require their own project-setting adjustments.
- **Wi-Fi does not connect:** check the selected profile, credentials, module firmware, and UART wiring. A placeholder profile will not connect as-is.
- **Commands do not move the vehicle:** confirm calibration and Wi-Fi readiness, PIN, line ending, TCP port, battery condition, and motor-supply operation.
- **Motion differs from the original vehicle:** recalibrate sensors and tune timing/PWM for the actual hardware. PWM duty and elapsed time do not directly measure wheel speed, distance, or turn angle.

Build output, workspace caches, and assignment PDFs are excluded through `.gitignore`.

For CCS import and workspace details, see the [TI CCS 12.4 project-management guide](https://software-dl.ti.com/ccs/esd/documents/users_guide_12.4.0/ccs_project-management.html).

## Author

**Camden Leibee**

NC State University · ECE 306 · Fall 2026
