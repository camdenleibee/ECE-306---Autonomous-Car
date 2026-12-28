// Timer B1: 10 ms clock. Timer B0: display, debounce, and DAC ramp.
#include "msp430.h"
#include "Include/macros.h"
#include "Include/ports.h"
#include "Include/functions.h"
#include "Include/project7_config.h"
#include "Include/project_time.h"
#include "Include/sensors.h"
#include "Include/drive.h"                 // Stop motor outputs promptly at the active command's deadline.

extern volatile unsigned char update_display;
extern volatile unsigned char sw1_debounce_active;
extern volatile unsigned char sw2_debounce_active;
extern volatile unsigned int sw1_debounce_count;
extern volatile unsigned int sw2_debounce_count;

static unsigned int display_count = 0;

#pragma vector = TIMER1_B0_VECTOR
__interrupt void Timer1_B0_ISR(void) {
    project_ms += P7_CONTROL_MS;               // Keep the existing 10 ms software clock.
    Sensors_Timer_Tick();                      // Sample only when the detector ADC is enabled.
    Drive_Timer_Tick();                        // Apply timed stopping without doing queue or LCD work inside the ISR.
}

#pragma vector = TIMER0_B0_VECTOR
__interrupt void Timer0_B0_ISR(void) {
    if (++display_count >= DISPLAY_RATE_200MS) {
        display_count = 0;
        update_display = TRUE;                // LCD work runs in foreground.
    }
    TB0CCR0 += TB0CCR0_INTERVAL;               // Schedule from the previous compare.
}

#pragma vector = TIMER0_B1_VECTOR
__interrupt void Timer0_B1_ISR(void) {
    switch (__even_in_range(TB0IV, 14)) {
        case 2:                               // SW1 debounce compare.
            if (sw1_debounce_active) {
                if (++sw1_debounce_count >= P7_BUTTON_TICKS) {
                    sw1_debounce_active = FALSE;
                    TB0CCTL1 &= ~CCIE;
                    P4IFG &= ~SW1;
                    P4IE |= SW1;
                }
            }
            TB0CCR1 += TB0CCR1_INTERVAL;
            break;

        case 4:                               // SW2 debounce compare.
            if (sw2_debounce_active) {
                if (++sw2_debounce_count >= P7_BUTTON_TICKS) {
                    sw2_debounce_active = FALSE;
                    TB0CCTL2 &= ~CCIE;
                    P2IFG &= ~SW2;
                    P2IE |= SW2;
                }
            }
            TB0CCR2 += TB0CCR2_INTERVAL;
            break;

        case 14:                              // B0 overflow advances the DAC command.
            DAC_Ramp_Process();
            break;

        default:
            break;
    }
}
