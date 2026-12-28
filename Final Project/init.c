// Initializes the four LCD text buffers and their pointers before normal operation.
// Main enables global interrupts after all hardware initialization is complete.

//------------------------------------------------------------------------------
// File: init.c
// Description: This file contains the initialization routines for software variables
//              and starting conditions. It clears the display lines and leaves
//              global interrupt enabling to main after hardware setup.
// Date: September 2026
// Name: Camden Leibee
// Compiler: Code Composer Version CCS12.4.0.00007_win64
// Globals Used: display_line, display, update_display
//------------------------------------------------------------------------------



#include "msp430.h"
#include <string.h>
#include "Include/macros.h"
#include "Include/functions.h"
#include "Include/ports.h"
#include "Include/LCD.h"

// Global Variables
extern char display_line[4][11];
extern char *display[4];
extern volatile unsigned char update_display;

// Clear and terminate each LCD row, assign row pointers, and reset display scheduling.
void Init_Conditions(void){
//------------------------------------------------------------------------------
// Function: Init_Conditions
// Description: Initializes the display arrays and resets update flags.
// Globals Used: display_line, display, update_display
//------------------------------------------------------------------------------
  int i;
  for(i = 0; i < 11; i++){
    display_line[0][i] = RESET_STATE;
    display_line[1][i] = RESET_STATE;
    display_line[2][i] = RESET_STATE;
    display_line[3][i] = RESET_STATE;
  }
  display_line[0][10] = 0;
  display_line[1][10] = 0;
  display_line[2][10] = 0;
  display_line[3][10] = 0;

  display[0] = &display_line[0][0];
  display[1] = &display_line[1][0];
  display[2] = &display_line[2][0];
  display[3] = &display_line[3][0];

  update_display = 0;

//------------------------------------------------------------------------------
}

