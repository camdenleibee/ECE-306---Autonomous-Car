// Legacy shape dispatcher retained from Project 4; not called by the current main.
// It selects a shape from event rather than using the detector-based p6_state sequence.

//------------------------------------------------------------------------------
// File: project4.c
// Description: This file contains the Project 4 wrapper function. It checks
//              the current movement event and calls the matching shape state
//              machine (straight line or circle) once per pass of the main
//              loop.
// Date: October 2026
// Name: Camden Leibee
// Compiler: Code Composer Version CCS12.4.0.00007_win64
// Globals Used: event
//------------------------------------------------------------------------------

#include "msp430.h"
#include "Include/macros.h"
#include "Include/functions.h"
#include "Include/ports.h"

extern char event;

// Call active state machine
// Dispatch the requested legacy shape without running a blocking movement loop.
void Project_4(void){
    switch(event){
        case STRAIGHT:      // Straight
            Run_Straight();
            break;
        case CIRCLE:        // Circle
            Run_Circle();
            break;
        case FIGURE8:       // Figure8
            Run_Figure8();
            break;
        case TRIANGLE:
            Run_Triangle();
            break;
        default:
            break;
    }
}

