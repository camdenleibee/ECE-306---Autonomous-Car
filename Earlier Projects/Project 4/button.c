

#include "msp430.h"
#include "Include/macros.h"

// Pull in the state machine globals from main.c
extern unsigned int shape_sequence;
extern char event;
extern char state;

void Button_Process(void) {
    // Check if SW1 (Pin 4.1) is physically pressed (logic 0)
    if (!(P4IN & SW1)) {
        // Only trigger a new shape if the car is completely stopped
        if (event == NONE) {
            state = WAIT; // Guarantee the 2-3 second safety delay

            if (shape_sequence == DO_CIRCLE) {
                event = CIRCLE;
            }
            else if (shape_sequence == DO_FIGURE8) {
                event = FIGURE8;
            }
            else if (shape_sequence == DO_TRIANGLE) {
                event = TRIANGLE;
            }
        }
    }
}
