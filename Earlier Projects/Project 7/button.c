// Legacy polling-based button handler. The current main loop uses the SW1 interrupt
// and start_requested instead; this handler is not called by main.



#include "msp430.h"
#include "Include/macros.h"

// Pull in the state machine globals from main.c
extern unsigned int shape_sequence;
extern char event;
extern char state;


#include "msp430.h"
#include "Include/macros.h"
#include "Include/ports.h"
#include "Include/movement.h"

// Treat one press/release cycle as one request in the legacy polling design.
void Button_Process(void) {
    static unsigned char sw1_ready = 1;

    if (P4IN & SW1) {                          // released
        sw1_ready = 1;
    }
    else if (sw1_ready && !seq_active) {       // pressed, and nothing running
        sw1_ready = 0;
        Start_Sequence();
    }
}


