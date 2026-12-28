//------------------------------------------------------------------------------
// File Name: interrupt_ports.c
// Description: Port interrupt service routines for SW1 (Port 4) and SW2 (Port 2).
//              Clears Lines 1-3 and writes active switch name to Line 4.
// Author: Camden Leibee
// Date: October 2026
//------------------------------------------------------------------------------

#include "msp430.h"
#include <string.h>
#include "Include/macros.h"
#include "Include/ports.h"


// External Globals
extern volatile unsigned char display_changed;
extern char display_line[4][11];
extern volatile unsigned char sw1_debounce_active;
extern volatile unsigned char sw2_debounce_active;
extern volatile unsigned int sw1_debounce_count;
extern volatile unsigned int sw2_debounce_count;

//------------------------------------------------------------------------------
// Function: Port4_ISR
// Description: Handles P4.1 (SW1) button press. Clears Lines 1-3, updates Line 4
//              with " Switch 1 ", blanks LCD backlight, and starts debounce timer.
// Source: PORT4_VECTOR (Pin P4.1 falling edge)
//------------------------------------------------------------------------------
#pragma vector = PORT4_VECTOR
__interrupt void Port4_ISR(void) {
    if (P4IFG & SW1) {
        P4IFG &= ~SW1;                       // Clear interrupt flag[cite: 15, 21]
        P4IE  &= ~SW1;                       // Disable SW1 interrupt during debounce[cite: 9, 21]

        // Turn off backlight and pause blinking[cite: 9, 21]
        P6OUT &= ~LCD_BACKLITE;

        // Start Debounce tracking via CCR1[cite: 8, 9, 21]
        sw1_debounce_active = TRUE;
        sw1_debounce_count  = RESET_STATE;
        TB0CCR1 = TB0R + TB0CCR1_INTERVAL;   // Schedule first debounce tick[cite: 21]
        TB0CCTL1 &= ~CCIFG;
        TB0CCTL1 |= CCIE;                    // Enable CCR1 interrupt[cite: 21]


        // Update Line 4 display[cite: 9, 21]
        strcpy(display_line[LINE_FOUR], " Switch 1 ");
        display_changed = TRUE;              // Signal display update needed[cite: 6, 9, 21]
    }
}

//------------------------------------------------------------------------------
// Function: Port2_ISR
// Description: Handles P2.3 (SW2) button press. Clears Lines 1-3, updates Line 4
//              with " Switch 2 ", blanks LCD backlight, and starts debounce timer.
// Source: PORT2_VECTOR (Pin P2.3 falling edge)
//------------------------------------------------------------------------------
#pragma vector = PORT2_VECTOR
__interrupt void Port2_ISR(void) {
    if (P2IFG & SW2) {
        P2IFG &= ~SW2;                       // Clear interrupt flag[cite: 21]
        P2IE  &= ~SW2;                       // Disable SW2 interrupt during debounce[cite: 9, 21]

        // Turn off backlight and pause blinking[cite: 9, 21]
        P6OUT &= ~LCD_BACKLITE;

        // Start Debounce tracking via CCR2[cite: 8, 9, 21]
        sw2_debounce_active = TRUE;
        sw2_debounce_count  = RESET_STATE;
        TB0CCR2 = TB0R + TB0CCR2_INTERVAL;   // Schedule first debounce tick[cite: 21]
        TB0CCTL2 &= ~CCIFG;
        TB0CCTL2 |= CCIE;                    // Enable CCR2 interrupt[cite: 21]

        // Update Line 4 display[cite: 9, 21]
        strcpy(display_line[LINE_FOUR], " Switch 2 ");
        display_changed = TRUE;              // Signal display update needed[cite: 6, 9, 21]
    }
}

