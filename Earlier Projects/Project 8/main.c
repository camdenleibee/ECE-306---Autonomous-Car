//------------------------------------------------------------------------------
// File Name: main.c
// Description: Initializes the board and services Project 8 serial and LCD tasks.
// Author: Camden Leibee
// Date: October 30, 2026
//------------------------------------------------------------------------------
#include "msp430.h"
#include "Include/functions.h"
#include "Include/macros.h"
#include "Include/motors.h"
#include "Include/serial.h"

char display_line[4][11];
char *display[4];
volatile unsigned char display_changed;
volatile unsigned char update_display;

// Retained for the ADC source files. Project 8 leaves ADC sampling disabled.
volatile unsigned int ADC_Thumb;
volatile unsigned int ADC_Channel = 0;

// Port ISRs post button events; Serial_NonBlocking consumes them once.
volatile unsigned char start_requested = FALSE;
volatile unsigned char action_requested = FALSE;
volatile unsigned char sw1_debounce_active = FALSE;
volatile unsigned char sw2_debounce_active = FALSE;
volatile unsigned int sw1_debounce_count = 0;
volatile unsigned int sw2_debounce_count = 0;

void main(void) {
    WDTCTL = WDTPW | WDTHOLD;
    __disable_interrupt();

    Init_Ports();
    PM5CTL0 &= ~LOCKLPM5;                  // Activate XT1 pins before clock startup.
    Init_Clocks();                         // 8 MHz SMCLK for both UARTs and timers.
    Init_Conditions();
    Init_Timer_B0();                       // LCD refresh and button debounce.
    TB0CTL &= ~TBIE;                       // Project 8 leaves the DAC ramp disabled.
    Init_Timer_B3();                       // LCD backlight PWM.
    Motor_Init();                         // Keep all wheel outputs off.
    Init_LCD();
    Init_LEDs();

    Init_Serial_UCA1(SERIAL_460800);        // J14 PC backchannel from HW8.
    Init_Timer_B1();                       // 10 ms clock for the LCD transmit status.
    Serial_App_Init();                     // Set up J9/A0 and the Waiting display.
    enable_interrupts();

    while (ALWAYS) {
        Serial_NonBlocking();              // Assemble commands and handle SW1/SW2.
        Display_Process();                // Transfer changed rows in foreground.
    }
}
