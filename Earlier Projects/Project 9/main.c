//------------------------------------------------------------------------------
// File Name: main.c
// Description: Initializes Project 9 hardware and services serial, IoT, and LCD tasks.
// Author: Camden Leibee
// Date: October 30, 2026
//------------------------------------------------------------------------------
#include "msp430.h"
#include "Include/functions.h"
#include "Include/ports.h"
#include "Include/macros.h"
#include "Include/motors.h"
#include "Include/serial.h"
#include "Include/project_time.h"          // Read the interrupt-driven millisecond clock.
#include "Include/drive.h"                 // Execute timed Wi-Fi movements in the foreground.

char display_line[4][11];
char *display[4];
volatile unsigned char display_changed;
volatile unsigned char update_display;

// Retained for the ADC source files. Project 8 leaves ADC sampling disabled.
volatile unsigned int ADC_Thumb;
volatile unsigned int ADC_Channel = 0;

// Port ISRs retain button events for later Project 9 controls.
volatile unsigned char start_requested = FALSE;
volatile unsigned char action_requested = FALSE;
volatile unsigned char sw1_debounce_active = FALSE;
volatile unsigned char sw2_debounce_active = FALSE;
volatile unsigned int sw1_debounce_count = 0;
volatile unsigned int sw2_debounce_count = 0;

void main(void) {
    unsigned long iot_reset_started;       // Remember when the reset waiting period began.
    unsigned char iot_reset_pending = TRUE; // Release reset only once during startup.
    WDTCTL = WDTPW | WDTHOLD;
    __disable_interrupt();

    Init_Ports();
    PM5CTL0 &= ~LOCKLPM5;                  // Activate XT1 pins before clock startup.
    Init_Clocks();                         // 8 MHz SMCLK for both UARTs and timers.
    Init_Conditions();
    Init_Timer_B0();                       // LCD refresh and button debounce.
    Init_Timer_B3();                       // LCD Backlight, PWM.
    Motor_Init();                         // Keep all wheel outputs off.
    Init_DAC();                           // Restore the existing motor-supply command ramp; wheels remain off until DAC_ready.
    Init_LCD();
    Init_LEDs();

    Init_Serial_UCA1(SERIAL_115200);        // J14 PC backchannel from HW8.
    Init_Timer_B1();                       // 10 ms clock for the LCD transmit status.
    Serial_App_Init();                     // Initialize the J9 bridge and automatic ESP32 setup.
    Drive_Init();                         // Begin stopped; phone commands require no SW2 arming step.
    iot_reset_started = Time_Now();        // Start timing while ports.c still holds EN low.
    enable_interrupts();                  // Let Timer B1 advance time and UARTs receive data.

    while (ALWAYS) {
        if (iot_reset_pending &&          // Check the deadline only while reset is pending.
            Time_Now() - iot_reset_started >= IOT_RESET_WAIT_MS) { // Use elapsed time across clock wraparound.
            P3OUT |= IOT_EN;              // Release the ESP32 after the minimum reset interval.
            iot_reset_pending = FALSE;    // Prevent later loop passes from repeating this startup action.
        }

        Serial_NonBlocking();              // Service the serial bridge, local commands, and IoT setup.
        Drive_Process();                  // Execute or finish one timed movement without blocking reception.
        Display_Process();                // Transfer changed rows in foreground.
    }
}
