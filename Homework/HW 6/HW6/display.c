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
extern volatile char one_time;
extern volatile unsigned int Time_Sequence;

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
