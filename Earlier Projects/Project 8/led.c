// Sets initial red/green indicator states. The LCD backlight is a separate PWM output.

//------------------------------------------------------------------------------
// File: led.c
// Description: This file contains the initialization and configuration logic
//              for the onboard LEDs. It sets the initial output states to turn
//              on both the red and green LEDs.
// Date: September 2026
// Name: Camden Leibee
// uVersion CCS12.4.0.00007_win64
// Globals Defined: None
//------------------------------------------------------------------------------


#include "msp430.h"
#include <string.h>
#include "Include/macros.h"
#include "Include/functions.h"
#include "Include/ports.h"
#include "Include/LCD.h"

// Clear the indicator output bits to establish the initial LED states.
void Init_LEDs(void){
//------------------------------------------------------------------------------
// LED Configurations
//------------------------------------------------------------------------------
// Clear both LED output bits for their initial off state.
  P1OUT &= ~RED_LED;
  P6OUT &= ~GRN_LED;
//------------------------------------------------------------------------------
}

