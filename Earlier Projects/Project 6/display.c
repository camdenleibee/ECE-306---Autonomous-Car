//------------------------------------------------------------------------------
// File: display.c
// Description: This file contains the display processing logic and the time-based
//              state machine. It manages LCD text updates and toggles the LEDs
//              based on predetermined timing sequences.
// Date: September 2026
// Name: Camden Leibee
// Compiler: Code Composer Version CCS12.4.0.00007_win64
// Globals Used: display_changed, update_display, one_time, Time_Sequence
//------------------------------------------------------------------------------

#include "msp430.h"
#include <string.h>
#include "Include/macros.h"
#include "Include/functions.h"
#include "Include/ports.h"
#include "Include/LCD.h"

// Global Variables
extern volatile unsigned char display_changed;
extern volatile unsigned char update_display;
extern char display_line[4][11];
extern volatile char one_time;
extern volatile unsigned int Time_Sequence;
extern volatile unsigned char thousands;
extern volatile unsigned char hundreds;
extern volatile unsigned char tens;
extern volatile unsigned char ones;
extern volatile unsigned int ADC_Thumb;
extern volatile unsigned int ADC_Left_Detect;
extern volatile unsigned int ADC_Right_Detect;
extern volatile unsigned char p6_state;


void Display_Process(void){
//------------------------------------------------------------------------------
// Function: Display_Process
// Description: Checks flags and triggers the LCD update function.
//------------------------------------------------------------------------------
  if(update_display){
    update_display = 0;
    if(display_changed){
      display_changed = 0;
      Display_Update(0,0,0,0);
    }
  }
}


void HEXtoBCD(int hex_value) {
//------------------------------------------------------------------------------
// Function: HEXtoBCD
// Description: Converts a raw 12-bit hex value from the ADC into individual
//              thousands, hundreds, tens, and ones digits for LCD output.
//------------------------------------------------------------------------------
    thousands = 0;
    hundreds = 0;
    tens = 0;
    ones = 0;

    while (hex_value >= 1000) {
        hex_value = hex_value - 1000;
        thousands++;
    }
    while (hex_value >= 100) {
        hex_value = hex_value - 100;
        hundreds++;
    }
    while (hex_value >= 10) {
        hex_value = hex_value - 10;
        tens++;
    }
    ones = hex_value;
}
void Sensor_Display(void) {
//------------------------------------------------------------------------------
// Function: Sensor_Display
// Description: Formats the LCD display lines with the active state of the
//              IR Emitter and the converted BCD values from the ADC sensors.
//------------------------------------------------------------------------------

    // 1. Line 0: Emitter Status
    // The IR LED is active-low, so if the bit is HIGH, the emitter is OFF.
    if (P2OUT & IR_LED) {
        strcpy(display_line[0], " IR: ON   ");
    } else {
        strcpy(display_line[0], " IR: OFF  ");
    }

    // 2. Line 1: Thumb Wheel
    HEXtoBCD(ADC_Thumb);
    strcpy(display_line[1], " THB:     "); // Setup the baseline string
    display_line[1][6] = thousands | 0x30;
    display_line[1][7] = hundreds | 0x30;
    display_line[1][8] = tens | 0x30;
    display_line[1][9] = ones | 0x30;


    // 3. Line 2: Left Detector
    HEXtoBCD(ADC_Left_Detect);
    strcpy(display_line[2], " LFT:     ");
    display_line[2][6] = thousands | 0x30;
    display_line[2][7] = hundreds | 0x30;
    display_line[2][8] = tens | 0x30;
    display_line[2][9] = ones | 0x30;

    // 4. Line 3: Right Detector
    HEXtoBCD(ADC_Right_Detect);
    strcpy(display_line[3], " RGT:     ");
    display_line[3][6] = thousands | 0x30;
    display_line[3][7] = hundreds | 0x30;
    display_line[3][8] = tens | 0x30;
    display_line[3][9] = ones | 0x30;



    display_changed = TRUE; // Push to screen
}

void Motion_Display(void) {

    // First update the thumbwheel and IR detector values
    Sensor_Display();

    // Replace only line 0 with movement status
    switch (p6_state) {

        case P6_IDLE:
            // Keep the emitter status from Sensor_Display()
            break;

        case P6_WAIT:
            strcpy(display_line[0], "WAIT 1 SEC");
            break;

        case P6_FORWARD:
            strcpy(display_line[0], "DRIVE FWD ");
            break;

        case P6_PAUSE:
            strcpy(display_line[0], "BLACK LINE");
            break;

        case P6_TURN:
            strcpy(display_line[0], "SPIN RIGHT");
            break;

        case P6_DONE:
            strcpy(display_line[0], "DETECTED  ");
            break;

        default:
            strcpy(display_line[0], "ERROR     ");
            break;
    }

    display_changed = TRUE;
}


void Carlson_StateMachine(void){
//------------------------------------------------------------------------------
// Function: Carlson_StateMachine
// Description: Time-based state machine handling LCD text and LEDs scaled
//              for the 50ms timer rate.
//------------------------------------------------------------------------------
    switch(Time_Sequence){
      case S1250:
        if(one_time){
          Init_LEDs();
         // lcd_BIG_mid();
          display_changed = TRUE;
          one_time = RESET_STATE;
        }
        Time_Sequence = RESET_STATE;
        break;
      case S1000:
        if(one_time){
          P6OUT |= GRN_LED;
          one_time = RESET_STATE;
        }
        break;
      case S750:
        if(one_time){
          P1OUT |= RED_LED;
          P6OUT &= ~GRN_LED;
          one_time = RESET_STATE;
        }
        break;
      case S500:
        if(one_time){
        //  lcd_BIG_bot();
          P6OUT |= GRN_LED;
          display_changed = TRUE;
          one_time = RESET_STATE;
        }
        break;
      case S250:
        if(one_time){
          one_time = RESET_STATE;
        }
        break;
      default: break;
    }
}
