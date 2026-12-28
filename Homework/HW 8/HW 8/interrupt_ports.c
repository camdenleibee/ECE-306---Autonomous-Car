#include "msp430.h"
#include "Include/macros.h"
#include "Include/ports.h"

// SW1 selects 115,200 baud; the foreground copies and clears this event.
extern volatile unsigned char start_requested;
// SW2 selects 460,800 baud.
extern volatile unsigned char action_requested;
extern volatile unsigned char sw1_debounce_active;
extern volatile unsigned char sw2_debounce_active;
extern volatile unsigned int sw1_debounce_count;
extern volatile unsigned int sw2_debounce_count;

#pragma vector = PORT4_VECTOR
__interrupt void Port4_ISR(void) {
    if (!(P4IFG & SW1)) return;
    P4IFG &= ~SW1;
    P4IE &= ~SW1;
    start_requested = TRUE;
    sw1_debounce_active = TRUE;
    sw1_debounce_count = 0;
    TB0CCR1 = TB0R + TB0CCR1_INTERVAL;
    TB0CCTL1 &= ~CCIFG;
    TB0CCTL1 |= CCIE;
}

#pragma vector = PORT2_VECTOR
__interrupt void Port2_ISR(void) {
    if (!(P2IFG & SW2)) return;
    P2IFG &= ~SW2;
    P2IE &= ~SW2;
    action_requested = TRUE;
    sw2_debounce_active = TRUE;
    sw2_debounce_count = 0;
    TB0CCR2 = TB0R + TB0CCR2_INTERVAL;
    TB0CCTL2 &= ~CCIFG;
    TB0CCTL2 |= CCIE;
}
