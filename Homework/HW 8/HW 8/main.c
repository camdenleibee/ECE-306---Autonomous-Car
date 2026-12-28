//------------------------------------------------------------------------------
// File Name: main.c
// Description: Initializes HW8 hardware and services the serial/LCD tasks.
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

// Retained for the ADC source files; ADC sampling is not started in HW8.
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
    TB0CTL &= ~TBIE;                       // HW8 does not use the DAC ramp.
    Init_Timer_B3();                       // LCD backlight PWM.
    Motor_Init();                         // Keep all wheel outputs off.
    Init_LCD();
    Init_LEDs();

    Init_Serial_UCA0(SERIAL_460800);
    Init_Serial_UCA1(SERIAL_460800);
    Init_Timer_B1();                       // Existing 10 ms software clock.
    Serial_App_Init();                     // Prepare the five-second splash.
    enable_interrupts();

    while (ALWAYS) {
        Serial_NonBlocking();              // Buttons, two-second delay, RX text.
        Display_Process();                // Transfer changed rows in foreground.
    }
}
