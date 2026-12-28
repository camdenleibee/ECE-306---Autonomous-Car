HW8 repair and first board test — October 30, 2026

The code implements the software behavior in the AD2 assignment, which we will measure with your AD3 later. The PC forwarding exercise is a different signal path. For this version, a button starts an A1 transmission and the external A1 loopback returns the bytes to A1's receiver.

The Debug build was compiled and linked with TI MSP430 compiler 21.6.1.LTS for MSP430FR2355. Host tests exercised the actual serial, state-machine, timer ISR, port ISR, software clock, and foreground display source files with substitute registers. Physical LCD operation, jumper contacts, and baud accuracy still need the board test below. The board has not been flashed as part of this repair.

What prevented the old version from working

| Problem | Effect | Repair |
| --- | --- | --- |
| `main` cleared `start_requested` and `action_requested` before the serial task read them. | A button interrupt could occur, but its request disappeared. | Only the serial foreground task copies and clears those flags. |
| The two-second counter depended on `Time_Sequence`, which no ISR incremented. | The waiting state never reached its send time. | Use the existing `Time_Now()` clock advanced by Timer B1 every 10 ms. |
| `Init_Serial_UCA1` configured A0 registers, including `UCA0CTLW1`, in several places. | A1 did not receive a complete UART initialization. | A1 initialization consistently uses `UCA1...` registers, including `UCA1CTLW0`. |
| The A1 transmit helper filled the A0/IOT buffer, while the A1 TX ISR read the USB buffer. | The ISR did not send the intended message. | The helper and ISR both use `usb_TX_buf` and `usb_tx`. |
| The LCD foreground code consumed the A0/IOT receive ring. | A message received through A1 could never reach the displayed row. | Consume `USB_Ring_Rx`, filled by A1's RX interrupt. |
| Startup selected 115,200 and had no complete five-second splash state. | The final AD2 assignment behavior was missing. | Start both UARTs at 460,800, show the splash for five seconds, then show Baud and its value. |
| Release/project metadata still selected FR2353. | Changing build configurations could select the wrong device. | Debug, Release, and project metadata now select FR2355 and exclude the old FR2353 linker file. |

The assignment first describes a 115,200 bring-up test, then explicitly says to change the final startup to 460,800. This code follows that final startup requirement.

The files you should understand first

| File | Job |
| --- | --- |
| `main.c` | Initialize hardware, enable interrupts, repeatedly call the serial and LCD tasks. |
| `serial_state_machine.c` | Own the splash, button actions, two-second deadline, baud text, and received-character placement. |
| `serial.c` | Configure A0/A1 and prepare the A1 transmit buffer. |
| `interrupt_serial.c` | Read received bytes and send one queued byte per TX-ready interrupt. |
| `Include/serial.h` | Declare baud selections, shared serial buffers, and serial functions. |
| `interrupt_ports.c` | Post a button event and start its debounce timer. |
| `interrupt_timers.c` | Advance the 10 ms clock, request LCD refreshes, and re-enable debounced buttons. |
| `display.c` | Transfer changed LCD rows in the foreground at the existing refresh interval. |

The older movement/sensor source files remain in this HW8 copy, but the HW8 main does not run the movement state machine, ADC conversions, or DAC ramp. Timer B3 supplies the LCD backlight, and motor initialization keeps the wheel outputs off. Your separate Project 7 folder was not edited. UART pin selection in `ports.c` was already correct; its only change is a SW2 comment.

How one button press travels through the system

1. SW1 causes the Port 4 interrupt. It sets `start_requested`, disables further SW1 interrupts temporarily, and schedules debounce compares. SW2 uses Port 2 and `action_requested`.
2. The foreground serial task copies and clears the event flags with interrupts briefly masked. This prevents losing a new event between reading and clearing a flag.
3. SW1 configures both ports for 115,200; SW2 configures both for 460,800. The task clears LCD lines 1 and 2, sets the baud text, clears the old receive queue, and records the current time.
4. The foreground keeps running. Once at least 2,000 ms have elapsed, it copies `"NCSU  #1"` into the A1 TX buffer and enables `UCTXIE`. There are exactly two spaces between U and #. The NUL terminates the C string but is not transmitted; no CR/LF is appended.
5. A1's transmit-ready interrupt supplies one character to `UCA1TXBUF`. Hardware shifts that character onto P4.3. The ISR disables TX interrupts after the final character.
6. With the external loopback installed, the wire carries A1 TX back to A1 RX on P4.2. A1's receive interrupt reads `UCA1RXBUF` and places that byte in the USB receive ring.
7. The foreground reads the ring and writes the received printable characters into LCD line 1. Timer B0 requests a display refresh every 200 ms; `Display_Process()` transfers the prepared rows to the LCD.

The signal path is:

```text
SW1 / SW2 -> foreground baud selection -> two-second deadline
        -> A1 TX interrupt -> P4.3 / J14 MCU TX
        -> external loopback jumper -> J14 MCU RX / P4.2
        -> A1 RX interrupt -> USB receive ring -> foreground -> LCD line 1
```

There is no UART waiting loop in either ISR. Case 4 runs because TXIFG indicates TXBUF can accept another byte. The foreground checks whether a transmission is still active before changing its baud. The short foreground copy loops prepare a message or consume available characters; they do not wait for hardware.

A0 is configured at the same baud and its receive ISR captures its last byte in `uca0_rx_test`. The AD2 button/display task sends on A1. It does not forward A1 data through A0. A zero in `uca0_rx_test` is therefore expected during this A1-only test.

First board test — before setting up AD3

1. End the old CCS debug session. Save/close any stale editor tabs before reopening the repaired files; do not save old editor contents over the repaired files. Refresh the `HW 8` project (F5). Close and reopen the project if CCS has cached its old device settings. Confirm device MSP430FR2355 and select the Debug configuration.
2. Disconnect board power before repositioning jumpers. At J14, use the **FRAM/MCU loopback** from Configuration 1 on page 2 of the AD2 handout: one jumper joins the two MCU-side TX/RX pins, on the back side nearest the LCD. Remove the two normal PC pass-through jumpers before fitting this loopback. A jumper across the front/USB-side pair tests the PC adapter instead.
3. J9 can remain in its Configuration 1 A0 loopback position. It does not determine whether this A1 message returns. The essential connection for this test is J14's MCU TX-to-MCU RX loopback.
4. Reconnect power. In CCS, clean and build HW8, then start Debug to load the new program. If CCS stops at `main`, click Resume. Disable old breakpoints for the first test and let the program run continuously. Termite is not needed for this procedure.
5. For approximately five seconds, the splash is:

```text
   NCSU
 WOLFPACK
  ECE306
   HW 8
```

After the splash:

```text
          
          
   Baud   
 460,800  
```

6. Press SW1 once and release. Lines 1 and 2 clear, line 4 changes to `115,200`, and after about two seconds the returned message should appear:

```text
NCSU  #1  
          
   Baud   
 115,200  
```

7. Press SW2 once and release. The same sequence occurs at `460,800`. A repeated press of the same button also clears the rows and sends again. Allow up to one LCD refresh interval after reception for the visible update.
8. For the missing-loopback test, power off, remove only the J14 MCU loopback, power on, wait for the splash to finish, and press a button. The TX message still goes out after two seconds, but line 1 stays blank because nothing returned to A1 RX. Restore the jumper with power off and repeat. Each powered-off restart shows the splash again and starts at 460,800.

A button pressed during the splash is held as a pending request until the splash ends. A new press during the two-second wait restarts that wait with the selected baud. A request arriving during transmission remains pending until the transmission finishes. If both flags are pending together, SW1 takes priority. These policies keep the foreground small and avoid changing baud in the middle of a byte.

If a board check fails

Pause only after allowing the running board time to finish the test. The debugger's running-state read error does not prove the UART failed.

| What to inspect | What it tells you |
| --- | --- |
| `project_ms`, resume briefly, then pause again | It should increase; otherwise the software clock is not being serviced. |
| Breakpoint at the start of the SW1/SW2 handler | A button reaches its port interrupt. Remove the breakpoint afterward. |
| `display_line[3]` | Should hold the selected baud text. |
| `UCA1BRW` and `UCA1MCTLW` in the Registers view | 115,200: 4 and 0x5551. 460,800: 17 and 0x4A00. A0 should match. |
| `uca1_rx_test` | After a complete successful loopback message, normally 49 / `'1'`, the final character. This variable is not reset on each button press; use the cleared LCD row to judge a new transaction. |
| `USB_Ring_Rx` and read/write indices | The ring retains bytes even after consumption; equal indices mean it has been drained. |
| `display_line[0]` has `NCSU  #1` but the physical LCD is blank | Investigate the LCD transfer/display path. |
| Baud changes and TX interrupts finish, but no new A1 receive activity | The next step is measuring the external A1 signal path with AD3. It does not by itself prove a solder fault. |

The old A0 external-loopback difficulty is not automatically resolved by this software repair. The earlier continuity passes are still useful evidence. We will use AD3 measurements if the new A1 board test does not return bytes, rather than infer a hardware fault from continuity alone.

Validation and saved copies

- TI Debug compilation and linking passed for MSP430FR2355. The toolchain still prints ULP power-advice remarks; these are not compile errors. Release device settings were corrected, but Release was not independently built.
- Host behavior tests passed for splash and send deadlines, real port/timer ISR logic, debounce re-enable, both baud settings, repeated presses, pending presses during TX, connected/disconnected loopback simulation, ring wrap/full handling, TX bounds, LCD row bounds, CR/LF filtering, 32-bit clock wrap, and interrupt-enable restoration.
- The host substitutes do not simulate electrical timing, FRAM execution, the crystal, or the physical LCD controller. The real target build verifies target compilation/linkage; the first board test verifies operation on your hardware.
- Original project backup: `C:\Users\camde\OneDrive\Documents\ChatGPT\Embedded Systems (Line Follow)\backups\HW8-before-fix-20261030`.
- Validation sources and build logs: `C:\Users\camde\OneDrive\Documents\ChatGPT\Embedded Systems (Line Follow)\output\HW8-validation`.

Assignment sources: `ECE306 Homework 08_AD2.pdf`, pages 2–4, for loopback, timing, baud selections, and grading behavior; `Lecture 13 - eUSCI0 to eUSCI1 The Big Picture.pdf` for RX rings and foreground-buffer/TX-interrupt structure. The PC homework was read to distinguish its forwarding exercise from the chosen AD2 task. AD3 scope setup and measured baud confirmation remain the next stage after the board behavior is confirmed.

UART register reference: [TI MSP430FR4xx/FR2xx Family User's Guide](https://www.ti.com/lit/ug/slau445g/slau445g.pdf), eUSCI_A UART chapter, for software reset, TXIFG, TXBUF, and UCLISTEN behavior.
