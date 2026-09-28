
#include "msp430.h"
#include "Include/macros.h"
#include "Include/functions.h"
#include "Include/ports.h"


// Globals from main.c
extern unsigned int cycle_time;
extern unsigned int time_change;
extern unsigned int delay_start;
extern unsigned int right_motor_count;
extern unsigned int left_motor_count;
extern unsigned int segment_count;
extern char state;
extern char event;

// Sub-state function prototypes
void wait_case(void);
void start_case(void);
void run_case(void);
void end_case(void);

void Run_Straight(void) {
    switch (state) {
        case WAIT:
            wait_case();
            break;
        case START:
            start_case();
            break;
        case RUN:
            run_case();
            break;
        case END:
            end_case();
            break;
        default:
            break;
    }
}

void Run_Circle(void) {
    // Stub for circle state machine (to be implemented next)
}

// 1. Delay 2-3 seconds so fingers clear the car
void wait_case(void) {
    if (time_change) {
        time_change = 0;
        if (delay_start++ >= WAITING2START) {
            delay_start = 0;
            state = START;
        }
    }
}

// 2. Reset counters and start rolling forward
void start_case(void) {
    cycle_time = 0;
    right_motor_count = 0;
    left_motor_count = 0;
    segment_count = 0;
    Forward();               // Low-level motor function in motion.c
    state = RUN;
}

// 3. Balance wheel speeds and count distance
void run_case(void) {
    if (time_change) {
        time_change = 0;
        if (segment_count <= TRAVEL_DISTANCE) {
            if (right_motor_count++ >= RIGHT_COUNT_TIME) {
                P6OUT &= ~R_FORWARD; // Turn off right wheel pulse
            }
            if (left_motor_count++ >= LEFT_COUNT_TIME) {
                P6OUT &= ~L_FORWARD; // Turn off left wheel pulse
            }
            if (cycle_time >= WHEEL_COUNT_TIME) {
                cycle_time = 0;
                right_motor_count = 0;
                left_motor_count = 0;
                segment_count++;
                Forward();           // Turn both wheels back on for next interval
            }
        } else {
            state = END;
        }
    }
}

// 4. Stop and reset
void end_case(void) {
    All_Mot_OFF();           // Turn all motors completely off
    state = WAIT;            // Reset state ready for next run
    event = NONE;            // Main loop stops calling Run_Straight()
}

