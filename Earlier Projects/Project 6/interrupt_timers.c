//------------------------------------------------------------------------------
// File Name: interrupts_timers.c
// Description: Interrupt Service Routines for Timer B0 capture/compare registers.
// Author: Camden Leibee
// Date: October 2026
//------------------------------------------------------------------------------

#include "msp430.h"
#include <string.h>
#include "Include/macros.h"
#include "Include/ports.h"

// External Globals
extern volatile unsigned int Time_Sequence;
extern volatile unsigned char update_display;
extern volatile char one_time;
extern volatile unsigned char sw1_debounce_active;
extern volatile unsigned char sw2_debounce_active;
extern volatile unsigned int sw1_debounce_count;
extern volatile unsigned int sw2_debounce_count;
extern volatile unsigned int p6_ticks;

// Local ISR State Variables
static unsigned int blink_count = 0;
static unsigned int display_count = 0;

//------------------------------------------------------------------------------
// Function: Timer0_B0_ISR
// Description: Handles Timer B0 CCR0 interrupt occurring every 50ms.
//              Manages backlight blink, display update flag, and Time_Sequence.
// Source: TIMERO_B0_VECTOR (CCR0 compare)
// Globals Used: Time_Sequence, update_display, one_time, sw1_debounce_active, sw2_debounce_active
//------------------------------------------------------------------------------

#pragma vector = TIMER0_B0_VECTOR
__interrupt void Timer0_B0_ISR(void) {
    // 1. Backlight Flashing (only if neither switch is being debounced)
    if (!sw1_debounce_active && !sw2_debounce_active) {
        if (++blink_count >= BLINK_RATE_500MS) {
            blink_count = 0;
            //P6OUT ^= LCD_BACKLITE;           // Toggle LCD backlight every 500ms
        }
    }
    // 2. Display Update Tick (200ms)
    if (++display_count >= DISPLAY_RATE_200MS) {
        display_count = 0;
        update_display = TRUE;               // Flag main loop to run Display_Process
        }

    // 3. Time Sequence Generation
    one_time = TRUE;
    if (++Time_Sequence > TIME_SEQ_MAX) {
        Time_Sequence = RESET_STATE;
    }

    // 4. Project 6 movement timer
    p6_ticks++;

    // Schedule next 50ms interrupt
    TB0CCR0 += TB0CCR0_INTERVAL;


}

//------------------------------------------------------------------------------
// Function: Timer0_B1_ISR
// Description: Handles Timer B0 CCR1-CCR6 and overflow events.
//              CCR1 debounces Switch 1; CCR2 debounces Switch 2.
// Source: TIMER0_B1_VECTOR
// Globals Used: sw1_debounce_count, sw2_debounce_count, sw1_debounce_active, sw2_debounce_active
//------------------------------------------------------------------------------
#pragma vector = TIMER0_B1_VECTOR
__interrupt void Timer0_B1_ISR(void) {
    switch (__even_in_range(TB0IV, 14)) {
        case 0: break;
        case 2: // Vector 2: CCR1 (SW1 Debounce)
            if (sw1_debounce_active) {
                if (++sw1_debounce_count >= DEBOUNCE_TIME_1000MS) {
                    sw1_debounce_active = RESET_STATE;
                    TB0CCTL1 &= ~CCIE;       // Disable CCR1 interrupt
                    P4IFG &= ~SW1;           // Clear stale switch flag
                    P4IE |= SW1;             // Re-enable SW1 interrupt
                }
            }
            TB0CCR1 += TB0CCR1_INTERVAL;     // Re-arm CCR1 offset
            break;

        case 4: // Vector 4: CCR2 (SW2 Debounce)
            if (sw2_debounce_active) {
                if (++sw2_debounce_count >= DEBOUNCE_TIME_1000MS) {
                    sw2_debounce_active = RESET_STATE;
                    TB0CCTL2 &= ~CCIE;       // Disable CCR2 interrupt
                    P2IFG &= ~SW2;           // Clear stale switch flag
                    P2IE |= SW2;             // Re-enable SW2 interrupt
                }
            }
            TB0CCR2 += TB0CCR2_INTERVAL;     // Re-arm CCR2 offset
            break;

        case 14: // Vector 14: TBIFG (Overflow - not used)
        default:
            break;
    }
}







