// Helpers enable/disable switch interrupts; actual pin setup is in ports.c.
// Debounce completion in interrupt_timers.c re-enables the appropriate interrupt.

//------------------------------------------------------------------------------
// File Name: switch.c
// Description: Contains helper functions for switches SW1 and SW2.
//              Hardware interrupts in interrupt_ports.c detect button presses.
// Author: Camden Leibee
// Date: October 9, 2026
// Compiler: Code Composer Studio CCS12.4.0.00007_win64
//------------------------------------------------------------------------------

#include "msp430.h"
#include "Include/macros.h"
#include "Include/ports.h"
#include "Include/functions.h"

// External state machine / sequence triggers
extern char event;
extern char state;
extern unsigned int shape_sequence;

//------------------------------------------------------------------------------
// Function: Init_Switches
// Description: Initializes switch states or variables if needed at startup.
// Inputs: None
// Outputs: None
// Globals Used: None
//------------------------------------------------------------------------------
// No additional work here: ports.c already configures switch hardware.
void Init_Switches(void) {
    // Initial hardware pin setup is handled in Init_Port_4 and Init_Port_2
}

//------------------------------------------------------------------------------
// Function: enable_switch_SW1
// Description: Enables the interrupt for Switch 1 on Port 4.
// Inputs: None
// Outputs: None
// Globals Used: None
//------------------------------------------------------------------------------
// Clear a stale SW1 flag before allowing its next port interrupt.
void enable_switch_SW1(void) {
    P4IFG &= ~SW1;                           // Clear existing flag
    P4IE  |=  SW1;                           // Enable Port 4 interrupt for SW1
}

//------------------------------------------------------------------------------
// Function: enable_switch_SW2
// Description: Enables the interrupt for Switch 2 on Port 2.
// Inputs: None
// Outputs: None
// Globals Used: None
//------------------------------------------------------------------------------
// Clear a stale SW2 flag before allowing its next port interrupt.
void enable_switch_SW2(void) {
    P2IFG &= ~SW2;                           // Clear existing flag
    P2IE  |=  SW2;                           // Enable Port 2 interrupt for SW2
}

//------------------------------------------------------------------------------
// Function: disable_switch_SW1
// Description: Disables the interrupt for Switch 1 on Port 4.
// Inputs: None
// Outputs: None
// Globals Used: None
//------------------------------------------------------------------------------
// Mask SW1 interrupts without changing the physical input configuration.
void disable_switch_SW1(void) {
    P4IE &= ~SW1;                            // Disable Port 4 interrupt for SW1
}

//------------------------------------------------------------------------------
// Function: disable_switch_SW2
// Description: Disables the interrupt for Switch 2 on Port 2.
// Inputs: None
// Outputs: None
// Globals Used: None
//------------------------------------------------------------------------------
// Mask SW2 interrupts without changing the physical input configuration.
void disable_switch_SW2(void) {
    P2IE &= ~SW2;                            // Disable Port 2 interrupt for SW2
}

