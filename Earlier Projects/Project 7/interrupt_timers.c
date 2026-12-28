// Timer B0 supplies 50 ms timing, display scheduling, debounce, and the DAC ramp.
// CCR0/CCR1/CCR2 events and timer overflow are separate events on the same counter.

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
#include "Include/functions.h"
#include "Include/project7_config.h"
#include "Include/project_time.h"
#include "Include/motors.h"

// One B0 overflow performs one bounded DAC-code step; DAC_ready means commanded, not measured, voltage.
void DAC_Ramp_Process(void);

#pragma vector = TIMER1_B0_VECTOR
__interrupt void Timer1_B0_ISR(void) {
    // Advance the software clock by one B1 interval, not by one CPU instruction.
    project_ms += P7_CONTROL_MS;
    Motor_Timer_Tick();
}

// External Globals
extern volatile unsigned int Time_Sequence;
// B0 ISR request for a 200 ms foreground display refresh.
extern volatile unsigned char update_display;
extern volatile char one_time;
extern volatile unsigned char sw1_debounce_active;
extern volatile unsigned char sw2_debounce_active;
extern volatile unsigned int sw1_debounce_count;
extern volatile unsigned int sw2_debounce_count;
extern volatile unsigned int p6_ticks;
// Software copy of the 12-bit DAC command currently written to SAC3DAT.
extern volatile unsigned int DAC_data;
// Ramp-complete flag, not feedback proving the motor supply reached a measured voltage.
extern volatile unsigned char DAC_ready;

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
// Advance the 50 ms counters and schedule the next CCR0 event from the last compare.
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
    // Schedule relative to the previous compare to avoid accumulating ordinary ISR latency.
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
// Dispatch SW1/SW2 debounce compares and the separate DAC overflow event.
__interrupt void Timer0_B1_ISR(void) {
    switch (__even_in_range(TB0IV, 14)) {
        case 0: break;
        case 2: // Vector 2: CCR1 (SW1 Debounce)
            if (sw1_debounce_active) {
                if (++sw1_debounce_count >= P7_BUTTON_TICKS) {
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
                if (++sw2_debounce_count >= P7_BUTTON_TICKS) {
                    sw2_debounce_active = RESET_STATE;
                    TB0CCTL2 &= ~CCIE;       // Disable CCR2 interrupt
                    P2IFG &= ~SW2;           // Clear stale switch flag
                    P2IE |= SW2;             // Re-enable SW2 interrupt
                }
            }
            TB0CCR2 += TB0CCR2_INTERVAL;     // Re-arm CCR2 offset
            break;

        // Overflow occurs about every 131 ms with this continuous timer configuration.
        case 14:
            DAC_Ramp_Process();
            break;
        default:
            break;
    }
}








