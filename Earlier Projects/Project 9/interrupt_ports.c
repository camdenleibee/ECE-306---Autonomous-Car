#include "msp430.h"
#include "Include/macros.h"
#include "Include/ports.h"
#include "Include/motors.h"                // SW1 can remove physical motor output immediately.
#include "Include/commands.h"              // Foreground later cancels queued and partial movements.

// SW1 is an optional physical stop; phone driving does not require pressing SW2.
extern volatile unsigned char start_requested;
// SW2 retains an event flag for future use; it does not arm or start the vehicle.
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
    commands_stop_requested = 1;           // Prevent the foreground executor from restarting an old request.
    Motor_Stop();                         // Remove PWM output now instead of waiting for the serial queue.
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
