// Legacy timed shape routines; not the active Project 6/7 movement process.
// Their P6OUT wheel adjustments belong to the old GPIO/software-PWM design
// and do not control motor pins while Timer B3 owns those pins.


#include "msp430.h"
#include "Include/macros.h"
#include "Include/functions.h"
#include "Include/ports.h"
#include <string.h>

// Globals from main.c
extern unsigned int cycle_time;
extern unsigned int time_change;
extern unsigned int delay_start;
extern unsigned int right_motor_count;
extern unsigned int left_motor_count;
extern unsigned int segment_count;
extern unsigned int shape_sequence;
extern char state;
extern char event;


// LCD Vars
extern char display_line[4][11];
extern volatile unsigned char display_changed;

unsigned int fig8_segment = 0;
unsigned int triangle_segment = 0;
unsigned int triangle_stage = 0;

// Shared sub-states
void wait_case(void);
void end_case(void);

// Shape-specific run/start sub-states
void run_straight_case(void);
void run_circle_case(void);
void run_triangle_case(void);
void run_figure8_case(void);

void start_circle(void);
void start_straight(void);
void start_figure8(void);
void start_triangle(void);


//------------------------------------------------------------------------------
// Shape State Machines
//------------------------------------------------------------------------------
// Dispatch the legacy straight-path WAIT/START/RUN/END states.
void Run_Straight(void) {
    switch (state) {
        case WAIT:
            wait_case();        // Shared
            break;
        case START:
            start_straight();
            break;
        case RUN:
            run_straight_case();
            break;
        case END:
            end_case();         // Shared
            break;
        default:
            break;
    }
}

// Dispatch the legacy timed-circle states, not sensor-based line following.
void Run_Circle(void) {
    switch (state) {
        case WAIT:
            wait_case();        // Shared
            break;
        case START:
            start_circle();     // LCD Outputs Circle
            break;
        case RUN:
            run_circle_case();  // Specific Run
            break;
        case END:
            end_case();         // Shared
            break;
        default:
            break;
    }
}

// Dispatch the legacy triangle states using shared startup and finish handlers.
void Run_Triangle(void) {
    switch (state) {
        case WAIT:
            wait_case();             // Shared 2-3 sec delay
            break;
        case START:
            start_triangle();       // LCD Outputs "Triangle"
            break;
        case RUN:
            run_triangle_case();
            break;
        case END:
            end_case();              // Shared stop
            break;
        default:
            break;
    }
}
// Dispatch the legacy figure-eight states using its own segment counter.
void Run_Figure8(void){
    switch (state) {
        case WAIT:
            wait_case();        // Shared
            break;
        case START:
            start_figure8();     // LCD Outputs Figure 8
            break;
        case RUN:
            run_figure8_case(); // Specific Run
            break;
        case END:
            end_case();         // Shared
            break;
        default:
            break;
    }
}
//------------------------------------------------------------------------------
// Shared WAIT State (delays 2-3 seconds)
//------------------------------------------------------------------------------
// Consume timer-change events until the legacy startup-delay count is reached.
void wait_case(void) {
    if (time_change) {
        time_change = 0;
        if (delay_start++ >= WAITING2START) {
            delay_start = 0;
            state = START;
        }
    }
}
//------------------------------------------------------------------------------
// 2. Shape-Specific START States
//------------------------------------------------------------------------------
// Reset straight-path counters and issue the initial forward command.
void start_straight(void) {
    cycle_time = 0;
    right_motor_count = 0;
    left_motor_count = 0;
    segment_count = 0;
    Forward();
    state = RUN;
}

// Reset circle counters, label the LCD, and issue the initial forward command.
void start_circle(void) {
    cycle_time = 0;
    right_motor_count = 0;
    left_motor_count = 0;
    segment_count = 0;

    strcpy(display_line[0], "  CIRCLE  ");
    display_changed = TRUE;

    Forward();
    state = RUN;
}

// Reset triangle counters, label the LCD, and issue the initial forward command.
void start_triangle(void) {
    cycle_time = 0;
    right_motor_count = 0;
    left_motor_count = 0;
    segment_count = 0;
    triangle_segment = 0;

    strcpy(display_line[0], " TRIANGLE ");
    display_changed = TRUE;

    Forward();
    state = RUN;
}

// Reset figure-eight counters, label the LCD, and issue the initial forward command.
void start_figure8(void) {
    cycle_time = 0;
    right_motor_count = 0;
    left_motor_count = 0;
    segment_count = 0;
    fig8_segment = 0;

    strcpy(display_line[0], " FIGURE 8 ");
    display_changed = TRUE;

    Forward();
    state = RUN;
}

//------------------------------------------------------------------------------
// 3. Shape-Specific RUN States
//------------------------------------------------------------------------------
// Retained software-PWM straight-path logic; GPIO wheel-off writes are legacy.
void run_straight_case(void) {
    if (time_change) {
        time_change = 0;
        if (segment_count <= TRAVEL_DISTANCE) {
            if (right_motor_count++ >= RIGHT_COUNT_TIME) {
                P6OUT &= ~R_FORWARD;
            }
            if (left_motor_count++ >= LEFT_COUNT_TIME) {
                P6OUT &= ~L_FORWARD;
            }
            if (cycle_time >= WHEEL_COUNT_TIME) {
                cycle_time = 0;
                right_motor_count = 0;
                left_motor_count = 0;
                segment_count++;
                Forward();
            }
        } else {
            state = END;
        }
    }
}
// Retained timed-circle logic; unequal software counts originally set the curve.
void run_circle_case(void) {
    if (time_change) {
        time_change = 0;
        if (segment_count <= TRAVEL_DISTANCE_CIRCLE) {
            if (right_motor_count++ >= RIGHT_COUNT_TIME_CIRCLE) {
                P6OUT &= ~R_FORWARD;
            }
            if (left_motor_count++ >= LEFT_COUNT_TIME_CIRCLE) {
                P6OUT &= ~L_FORWARD;
            }
            if (cycle_time >= WHEEL_COUNT_TIME_CIRCLE) {
                cycle_time = 0;
                right_motor_count = 0;
                left_motor_count = 0;
                segment_count++;
                Forward();
            }
        } else {
            state = END;
        }
    }
}

// Alternate legacy straight-leg and pivot stages using timer-driven counters.
void run_triangle_case(void) {
    if (time_change) {
        time_change = 0;

        // 12 stages total (6 straight legs + 6 turns for 2 full triangles)
        if (triangle_stage < 12) {

            // EVEN STAGES (0, 2, 4...): Drive Straight
            if ((triangle_stage & 0x01) == 0) {
                if (segment_count <= TRI_STRAIGHT_TRAVEL) {
                    if (right_motor_count++ >= TRI_STRAIGHT_RIGHT) {
                        P6OUT &= ~R_FORWARD;
                    }
                    if (left_motor_count++ >= TRI_STRAIGHT_LEFT) {
                        P6OUT &= ~L_FORWARD;
                    }
                    if (cycle_time >= WHEEL_COUNT_TIME_TRI) {
                        cycle_time = 0;
                        right_motor_count = 0;
                        left_motor_count = 0;
                        segment_count++;
                        Forward();
                    }
                } else {
                    // Straight leg finished, advance to turn
                    segment_count = 0;
                    cycle_time = 0;
                    right_motor_count = 0;
                    left_motor_count = 0;
                    triangle_stage++;
                    Forward();
                }
            }
            // ODD STAGES (1, 3, 5...): Pivot Turn (e.g., Turn Right)
            else {
                if (segment_count <= TRI_TURN_TRAVEL) {
                    // Turn Right: Left wheel moves fast, Right wheel is off/slow
                    if (left_motor_count++ >= TRI_TURN_OUTSIDE) {
                        P6OUT &= ~L_FORWARD;
                    }
                    if (right_motor_count++ >= TRI_TURN_INSIDE) {
                        P6OUT &= ~R_FORWARD;
                    }
                    if (cycle_time >= WHEEL_COUNT_TIME_TRI) {
                        cycle_time = 0;
                        right_motor_count = 0;
                        left_motor_count = 0;
                        segment_count++;
                        Forward();
                    }
                } else {
                    // Turn finished, advance to next straight leg
                    segment_count = 0;
                    cycle_time = 0;
                    right_motor_count = 0;
                    left_motor_count = 0;
                    triangle_stage++;
                    Forward();
                }
            }
        } else {
            state = END; // Both triangles complete
        }
    }
}

// Alternate legacy circle segments with different wheel-count balances.
void run_figure8_case(void) {
    if (time_change) {
        time_change = 0; // Trigger once per timer tick

        // 4 segments total: 2 for Lap 1, 2 for Lap 2
        if (fig8_segment < 4) {

            // 1. Advance to the next circle once 360 degrees are complete
            if (segment_count >= FIG8_FULL_CIRCLE_TRAVEL) {
                segment_count = 0;
                fig8_segment++;
            }

            // 2. Steer based on Clockwise / Counterclockwise rules

            // Segments 1 and 3: Clockwise (Left wheel has more cycles)
            if ((fig8_segment == 1) || (fig8_segment == 3)) {
                if (left_motor_count++ >= FIG8_MORE_CYCLES) {
                    P6OUT &= ~L_FORWARD;
                }
                if (right_motor_count++ >= FIG8_LESS_CYCLES) {
                    P6OUT &= ~R_FORWARD;
                }
            }
            // Segments 0 and 2: Counterclockwise (Right wheel has more cycles)
            else {
                if (right_motor_count++ >= FIG8_MORE_CYCLES) {
                    P6OUT &= ~R_FORWARD;
                }
                if (left_motor_count++ >= FIG8_LESS_CYCLES) {
                    P6OUT &= ~L_FORWARD;
                }
            }

            // 3. Reset the software PWM period
            if (cycle_time >= WHEEL_COUNT_TIME_FIG8) {
                cycle_time = 0;
                right_motor_count = 0;
                left_motor_count = 0;
                segment_count++;
                Forward();
            }

        } else {
            state = END; // Both laps (4 full circles) complete
        }
    }
}
//------------------------------------------------------------------------------
// Shared END State
//------------------------------------------------------------------------------
// Stop motor commands and select which legacy shape a later request would run.
void end_case(void) {
    All_Mot_OFF();
    state = WAIT;
    event = NONE;

    // Advance to the next shape for the next button press
    if (shape_sequence == DO_CIRCLE) {
        shape_sequence = DO_FIGURE8;
    }
    else if (shape_sequence == DO_FIGURE8) {
        shape_sequence = DO_TRIANGLE;
    }
    else {
        shape_sequence = IDLE; // Completed all shapes. Car stays idle.
    }

}

