
#include "msp430.h"
#include "string.h"
#include "Include/macros.h"
#include "Include/ports.h"
#include "Include/movement.h"

// Motor function prototypes
void All_Mot_OFF(void);
void Forward(void);
void Reverse(void);
void Spin_ClockWise(void);
void Spin_Counter_ClockWise(void);

extern volatile unsigned int p6_ticks;
extern volatile unsigned int ADC_Left_Detect;
extern volatile unsigned int ADC_Right_Detect;
extern volatile unsigned char display_changed;

volatile unsigned char p6_state = P6_IDLE;

static unsigned int state_started = 0;
static unsigned int last_processed_tick = 0;



extern char display_line[4][11];


// Check whether either IR detector sees black
static unsigned char sees_black(void) {
    return (ADC_Left_Detect >= P6_BLACK_THRESHOLD ||
            ADC_Right_Detect >= P6_BLACK_THRESHOLD);
}


// Called when SW1 is pressed
void Start_Sequence(void) {

    if (p6_state != P6_IDLE)
        return;

    P2OUT |= IR_LED;  // Turn IR emitter ON

    All_Mot_OFF();

    p6_state = P6_WAIT;
    state_started = p6_ticks;
    last_processed_tick = p6_ticks;

    display_changed = TRUE;
}

void Sequence_Process(void) {
    unsigned int now = p6_ticks;
    unsigned int elapsed;

    static unsigned char saw_white = 0;
    static unsigned int pwm_count = 0;

    // Software PWM Governor: Generates a 10-tick duty cycle window
    if (++pwm_count >= 10) pwm_count = 0;

    // Duty cycles: 60% for forward approach, 20% crawl for precise turning
    unsigned char approach_power = (pwm_count < 6);
    unsigned char crawl_power = (pwm_count < 3);

    // =========================================================================
    // 1. HIGH-SPEED SENSOR POLLING & MOTOR CONTROL (Runs continuously)
    // =========================================================================
    if (p6_state == P6_FORWARD) {
        // Check if either detector has crossed the black tape threshold
        if (sees_black()) {
            p6_state = P6_OVERDRIVE;
            state_started = now;

            // Update LCD to reflect detection
            strcpy(display_line[0], "Black Line");
            strcpy(display_line[1], " Detected ");
            display_changed = TRUE;
        } else {
            // Pulse motors forward at 60% power
            if (approach_power) Forward(); else All_Mot_OFF();
        }
    }
    else if (p6_state == P6_OVERDRIVE) {
        // Briefly overdrive blindly to pull the center axis over the tape
        if (approach_power) Forward(); else All_Mot_OFF();
    }
    else if (p6_state == P6_TURN) {
        // Force sensors to sweep off the tape onto the white floor first
        if (!saw_white) {
            if (!sees_black()) saw_white = 1;
        }
        // Once on white, monitor for the exact millisecond the tape returns
        else {
            if (sees_black()) {
                All_Mot_OFF();
                p6_state = P6_DONE;
                display_changed = TRUE;
                return; // Immediate exit prevents PWM from re-enabling motors
            }
        }
        // Execute the rotation at 20% power to eliminate angular momentum overshoot
        if (crawl_power) Spin_ClockWise(); else All_Mot_OFF();
    }

    // =========================================================================
    // 2. TIMED SEQUENCE DELAYS (50ms Time Base)
    // =========================================================================
    if (now == last_processed_tick) return;

    last_processed_tick = now;
    elapsed = (unsigned int)(now - state_started);

    switch (p6_state) {

        case P6_WAIT:
            // Initial 1-second delay before moving
            if (elapsed >= 20) {
                p6_state = P6_FORWARD;
                state_started = now;
            }
            break;

        case P6_OVERDRIVE:
            // Coast forward for 150ms (3 ticks) to center the wheels
            if (elapsed >= 3) {
                All_Mot_OFF();
                p6_state = P6_PAUSE;
                state_started = now;
            }
            break;

        case P6_PAUSE:
            // Settle chassis momentum for 1 second before initiating turn
            if (elapsed >= 20) {
                p6_state = P6_TURN;
                state_started = now;
                saw_white = 0;             // Arm the off-white-on-black detection trap
            }
            break;

        case P6_TURN:
            // 10-second failsafe timeout for the slow crawl rotation
            if (elapsed >= 200) {
                All_Mot_OFF();
                p6_state = P6_ERROR;
            }
            break;

        default:
            break;
    }
}
