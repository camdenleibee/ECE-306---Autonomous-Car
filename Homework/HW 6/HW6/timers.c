//------------------------------------------------------------------------------
// File Name: timers.c
// Description: Initializes Timer B0 for 50ms time base, display updates,
//              backlight flashing, and switch debouncing.
// Author: Camden
// Date: October 9, 2026
//------------------------------------------------------------------------------

#include "msp430.h"
#include "Include/macros.h"

//------------------------------------------------------------------------------
// Function: Init_Timers
// Description: Wrapper function to initialize all project timers.
// Inputs: None
// Outputs: None
// Globals: None
//------------------------------------------------------------------------------


//------------------------------------------------------------------------------
// Function: Init_Timer_B0
// Description: Configures Timer B0 using SMCLK, continuous mode, /2 and /8
//              dividers. Configures CCR0 for 50ms ticks and prepares CCR1/CCR2
//              for switch debouncing.
//------------------------------------------------------------------------------
void Init_Timer_B0(void) {
    TB0CTL = RESET_REGISTER;                 // Clear TB0 control register
    TB0EX0 = RESET_REGISTER;                 // Clear TB0 expansion register

    TB0CTL |= TBSSEL__SMCLK;                 // Clock source = SMCLK (8MHz)
    TB0CTL |= MC__CONTINUOUS;                // Mode = Continuous up to 0xFFFF
    TB0CTL |= ID__2;                         // Prescaler divide by 2
    TB0EX0 |= TBIDEX__8;                     // Expansion divide by 8

    TB0CTL |= TBCLR;                         // Clear counter and divider flip-flops AFTER dividers set

    // CCR0 Setup (50ms base tick)
    TB0CCR0 = TB0CCR0_INTERVAL;              // Schedule first 50ms compare
    TB0CCTL0 &= ~CCIFG;                      // Clear CCR0 interrupt flag
    TB0CCTL0 |= CCIE;                        // Enable CCR0 interrupt

    // CCR1 Setup (SW1 Debounce - initialized disabled)
    TB0CCTL1 &= ~CCIE;                       // Disabled until SW1 pressed
    TB0CCTL1 &= ~CCIFG;

    // CCR2 Setup (SW2 Debounce - initialized disabled)
    TB0CCTL2 &= ~CCIE;                       // Disabled until SW2 pressed
    TB0CCTL2 &= ~CCIFG;

    // Timer Overflow disabled
    TB0CTL &= ~TBIE;                         // Disable overflow interrupt
    TB0CTL &= ~TBIFG;                        // Clear overflow flag
}


