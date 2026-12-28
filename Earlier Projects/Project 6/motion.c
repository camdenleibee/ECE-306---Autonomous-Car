//------------------------------------------------------------------------------
// File: motion.c
// Description: This file contains the instructions for the car to move forward
//                and reverse.
// Date: September 2026
// Name: Camden Leibee
// Compiler: Code Composer Version CCS12.4.0.00007_win64
// Globals Defined: None
//------------------------------------------------------------------------------
#include  "msp430.h"
#include  <string.h>
#include  "include\functions.h"
#include  "include\ports.h"

void ALL_Mot_OFF(void);
void Forward(void);
void Reverse(void);

void All_Mot_OFF(void){
    // Initialize values to zero (off)
    P6OUT  &= ~R_FORWARD;
    P6OUT  &= ~R_REVERSE;
    P6OUT  &= ~L_FORWARD;
    P6OUT  &= ~L_REVERSE;
}

void Forward(void){
    All_Mot_OFF();

    P6OUT |= R_FORWARD;     // Right Wheel Forward
    P6OUT |= L_FORWARD;     // Left Wheel Forward

}

void Reverse(void){
    All_Mot_OFF();
    P6OUT |= R_REVERSE;        // Right Wheel Backward
    P6OUT |= L_REVERSE;        // Left Wheel Backward
}

void Spin_ClockWise(void){     // Right wheel revere, left wheel forward
    All_Mot_OFF();
    P6OUT |= R_REVERSE;
    P6OUT |= L_FORWARD;
}

void Spin_Counter_ClockWise(void){     // Right wheel revere, left wheel forward
    All_Mot_OFF();
    P6OUT |= R_FORWARD;
    P6OUT |= L_REVERSE;
}

void check_simul_dir(void){
    // Left wheel: forward and reverse both on
    if ((P6IN & L_FORWARD) && (P6IN & L_REVERSE)){
        P6OUT &= ~L_FORWARD;
        P6OUT &= ~L_REVERSE;
        P1OUT |= RED_LED;
    }
    // Right wheel: forward and reverse both on
    if ((P6IN & R_FORWARD) && (P6IN & R_REVERSE)){
        P6OUT &= ~R_FORWARD;
        P6OUT &= ~R_REVERSE;
        P1OUT |= RED_LED;
    }
}
