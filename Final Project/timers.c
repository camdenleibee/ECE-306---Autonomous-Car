// Timer B0 is the continuous 50 ms/debounce time base and DAC ramp source.
// Timer B3 runs independently in up mode to generate wheel/backlight PWM.
// Timer B2 is a retained sequence timer and is not started by the current main.

//------------------------------------------------------------------------------
// File Name: timers.c
// Description: Initializes Timer B0 for 50ms time base, display updates,
//              backlight flashing, and switch debouncing.
// Author: Camden
// Date: October 9, 2026
//------------------------------------------------------------------------------

#include "msp430.h"
#include "Include/macros.h"
#include "Include/functions.h"
#include "Include/project7_config.h"



// Use SMCLK / 2 / 8 in continuous mode; compare offsets provide the 50 ms events.
// Configure the separate 50 ms/debounce schedule and overflow source for the DAC ramp.
void Init_Timer_B0(void) {
//------------------------------------------------------------------------------
// Function: Init_Timer_B0
// Description: Configures Timer B0 using SMCLK, continuous mode, /2 and /8
//              dividers. Configures CCR0 for 50ms ticks and prepares CCR1/CCR2
//              for switch debouncing.
//              Overflow is used for DAC
//------------------------------------------------------------------------------

    TB0CTL = RESET_REGISTER;                 // Clear TB0 control register
    TB0EX0 = RESET_REGISTER;                 // Clear TB0 expansion register

    TB0CTL |= TBSSEL__SMCLK;                 // Clock source = SMCLK (8MHz)
    TB0CTL |= ID__2;                         // Prescaler divide by 2
    TB0EX0 |= TBIDEX__8;                     // Expansion divide by 8
    TB0CTL |= MC__STOP;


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

    // Timer Overflow for DAC ramp
    TB0CTL &= ~TBIFG;                        // Clear overflow flag
    // This bit gates the B0 overflow interrupt used by the ramp, not CCR0's separate 50 ms interrupt.
    TB0CTL |= TBIE;                          // Enable overflow interrupt

    TB0CTL |= MC__CONTINUOUS;                // Start Timer: Mode = Continuous up to 0xFFFF
}


// 8 MHz /8 /8 gives 125 kHz; 1250 counts (CCR0=1249) provide the 10 ms software clock.
void Init_Timer_B1(void) {
    TB1CTL = TBSSEL__SMCLK | ID__8 | MC__STOP | TBCLR;
    TB1EX0 = TBIDEX__8;
    TB1CCR0 = P7_CONTROL_COUNTS;
    TB1CCTL0 = CCIE;
    TB1CTL |= MC__UP;
}

// Switch only the LCD channel on P6.0. Keep Timer B3 and the four wheel channels running.
void LCD_Backlight_Set(unsigned char enabled) {
    if (enabled) {
        if ((TB3CCTL1 & OUTMOD_7) != OUTMOD_7)
            TB3CCTL1 = OUTMOD_7;       // Resume reset/set PWM at the configured 50% duty.
    } else {
        TB3CCTL1 = 0;                  // Select software output mode with OUT low for a steady off state.
    }
}

// Set one shared PWM period and a separate compare/output mode for each channel.
// Hardware PWM shares one period across backlight and motor channels; CPU does not toggle each pulse.
void Init_Timer_B3(void)
{
//------------------------------------------------------------------------------
// SMCLK source, up count mode, shared wheel/backlight PWM
// TB3.1 P6.0 LCD_BACKLITE
// TB3.2 P6.1 R_FORWARD
// TB3.3 P6.2 R_REVERSE
// TB3.4 P6.3 L_FORWARD
// TB3.5 P6.4 L_REVERSE
//------------------------------------------------------------------------------

    // Configure while stopped; assignment also leaves the main divider at /1.
    TB3CTL = TBSSEL__SMCLK | MC__STOP | TBCLR;
    TB3EX0 = TBIDEX__1;

    // Up mode counts 0 through CCR0: about 160 Hz at 8 MHz and period 50005.
    PWM_PERIOD = WHEEL_PERIOD;
    TB3CCTL0 = 0;

    LCD_BACKLITE_DIMING = (WHEEL_PERIOD + 1U) / 2U; // Keep the illuminated setting at 50% PWM.
    LCD_Backlight_Set(TRUE);           // Light the startup calibration prompts and IP screen.

    // Output mode zero with OUT cleared forces this motor channel low, independent of timer matches.
    TB3CCTL2 = 0;
    RIGHT_FORWARD_SPEED = WHEEL_OFF;    // P6.1 Right forward initially off

    // Output mode zero with OUT cleared forces this motor channel low, independent of timer matches.
    TB3CCTL3 = 0;
    RIGHT_REVERSE_SPEED = WHEEL_OFF;    // P6.2 Right reverse initially off

    // Output mode zero with OUT cleared forces this motor channel low, independent of timer matches.
    TB3CCTL4 = 0;
    LEFT_FORWARD_SPEED = WHEEL_OFF;     // P6.3 Left forward initially off

    // Output mode zero with OUT cleared forces this motor channel low, independent of timer matches.
    TB3CCTL5 = 0;
    LEFT_REVERSE_SPEED = WHEEL_OFF;     // P6.4 Left reverse initially off

    TB3CTL |= MC__UP;                    // Start the timer in up mode
}

