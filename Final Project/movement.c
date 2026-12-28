// Project 10 poster approach, alignment, line following and TA-commanded exit.
#include "msp430.h"
#include "Include/macros.h"
#include "Include/ports.h"
#include "Include/project7_config.h"
#include "Include/project_time.h"
#include "Include/sensors.h"
#include "Include/motors.h"
#include "Include/steering.h"
#include "Include/movement.h"
#include "Include/drive_config.h"

static Poster_State movement_state;      // Foreground owns the poster state.
static unsigned long state_started;      // Timestamp on entry to the current state.
static unsigned long last_adc;           // Time of the last fresh ADC pair.
static unsigned int last_sequence;       // ADC publication already consumed.
static unsigned char turn_clockwise;     // The intercept command chooses the alignment direction.
static unsigned long exit_turn_ms;       // Duration for the selected clockwise or counterclockwise pivot.
static unsigned char exit_clockwise;     // The exit command chooses the outward pivot direction.
static unsigned char left_initial_contact; // True once the initial sweep has left its first tape contact.
static unsigned char confirming_black;   // True while checking continuous two-detector contact.
static unsigned long alignment_started;  // Shared deadline for the sweep and fine adjustments.
static int alignment_direction;          // Last useful fine-adjustment direction.
static unsigned long black_started;      // Start of continuous near-black confirmation.
static unsigned int entry_duration;      // Open-loop time to put the detectors on the poster.

static void Set_State(Poster_State next, unsigned long now) {
    movement_state = next;               // Publish the new phase for the drive controller and LCD.
    state_started = now;                 // Start its delay or timeout from the same transition.
}

void Movement_Stop(void) {
    Motor_Stop();                        // Remove wheel output before relinquishing the motors.
    P2OUT &= ~IR_LED;                     // Turn off the active-high emitter.
    Sensors_Set_Sampling(FALSE);         // Suspend A2/A3 sampling until the next poster attempt.
    movement_state = POSTER_IDLE;
}

static const char *fault_label;            // Preserve a concrete stop reason for the LCD.

static void Fail_Run(const char *label) {
    Movement_Stop();                      // All poster errors stop motion and power down sensing.
    P1OUT |= RED_LED;
    fault_label = label;
    movement_state = POSTER_ERROR;        // Leave a visible fault until a fresh TCP command.
}

// Accept each ADC pair once; a frozen stream stops the route instead of reusing old data.
static unsigned char Read_Fresh_Detectors(unsigned long now, unsigned int *left,
                                          unsigned int *right) {
    Sensor_Readings readings;

    Sensors_Read(&readings);
    if (readings.sequence == last_sequence) {  // Repeated readings do not prove fresh or stable contact.
        if (now - last_adc >= P7_ADC_TIMEOUT_MS)
            Fail_Run("ADC Error ");
        return FALSE;
    }
    last_sequence = readings.sequence;
    last_adc = now;
    Sensors_Normalize(&readings, left, right);
    return TRUE;
}

// Begin line acquisition only after the optional blind approach onto the poster.
static void Enable_Detectors(unsigned long now) {
    Sensor_Readings readings;
    Motor_Stop();                        // Hold position while illumination and ADC readings settle.
    Sensors_Read(&readings);
    last_sequence = readings.sequence;   // Do not reuse a detector sample left over from calibration.
    P2OUT |= IR_LED;
    Sensors_Set_Sampling(TRUE);
    Set_State(POSTER_IR_SETTLE, now);
}

unsigned char Movement_Start(unsigned long now, unsigned int entry_ms, unsigned char clockwise) {
    P1OUT &= ~RED_LED;                    // Clear the indication from a prior failed attempt.
    turn_clockwise = clockwise;
    entry_duration = entry_ms;
    if (!entry_duration) {
        Enable_Detectors(now);           // Zero is for an approach that already reached the poster.
    } else {
        if (!Motor_Forward(RIGHT_FORWARD_BASE, LEFT_FORWARD_BASE)) return FALSE;
        Set_State(POSTER_ENTRY, now);     // Keep the IR emitter and ADC off during the timed floor approach.
    }
    return TRUE;
}

// Drive on the existing forward command until either detector reaches tape.
static void Approach_Process(unsigned long now) {
    unsigned int left;
    unsigned int right;

    if (now - state_started >= POSTER_FIND_TIMEOUT_MS) {
        Fail_Run("Line Find ");
        return;
    }
    if (!Read_Fresh_Detectors(now, &left, &right)) return;  // Keep sensor freshness checks without blocking.
    if (left >= P7_BLACK_LEVEL || right >= P7_BLACK_LEVEL) {  // Both-white differences do not reliably identify a direction.
        Set_State(POSTER_ADVANCE, now);
    }
}

// Continue briefly after first tape contact to move the wheel pivot closer to the tape.
static void Approach_Advance_Process(unsigned long now) {
    unsigned int left;
    unsigned int right;

    if (now - state_started >= P7_APPROACH_ADVANCE_MS) {  // Sensor transitions must not restart or extend this overrun.
        Motor_Stop();
        Set_State(POSTER_INTERCEPT, now);
        return;
    }
    if (!Read_Fresh_Detectors(now, &left, &right)) return;  // Keep sensor freshness checks without blocking.
}

// ==================== 2. INITIAL ALIGNMENT (NO PD) ====================

// Leave the original contact, then stop when both sensors return near calibrated black.
static void Align_Process(unsigned long now) {
    unsigned int left;
    unsigned int right;

    if (now - state_started >= P7_ALIGN_TIMEOUT_MS) {  // End a missed continuous sweep and try short adjustments.
        Motor_Stop();
        confirming_black = FALSE;
        Set_State(POSTER_ALIGN_CHECK, now);
        return;
    }
    if (!Read_Fresh_Detectors(now, &left, &right)) return;  // Keep sensor freshness checks without blocking.
    if (!left_initial_contact) {
        if (left <= P7_WHITE_LEVEL || right <= P7_WHITE_LEVEL)  // Either sensor leaving tape arms the next both-black contact.
            left_initial_contact = TRUE;
        return;
    }
    if (left >= P7_ALIGN_BLACK_LEVEL && right >= P7_ALIGN_BLACK_LEVEL) {
        Motor_Stop();
        confirming_black = FALSE;
        Set_State(POSTER_ALIGN_CHECK, now);
    }
}

// Check alignment while stopped; use a small adjustment pulse if contact is not stable.
static void Confirm_Alignment(unsigned long now) {
    unsigned int left;
    unsigned int right;

    if (now - alignment_started >= P7_ALIGN_TOTAL_TIMEOUT_MS) {  // One shared limit prevents endless alignment attempts.
        Fail_Run("Align Err ");
        return;
    }
    if (now - state_started < P7_SETTLE_MS) return;  // Let the chassis coast to rest before checking alignment.
    if (!Read_Fresh_Detectors(now, &left, &right)) return;  // Keep sensor freshness checks without blocking.
    if (left < P7_ALIGN_BLACK_LEVEL || right < P7_ALIGN_BLACK_LEVEL) {
        confirming_black = FALSE;
        if (left >= P7_BLACK_LEVEL || right >= P7_BLACK_LEVEL) {  // Both-white differences do not reliably identify a direction.
            if (right > left) alignment_direction = 1;  // Stronger right contact requests a small clockwise shift.
            else if (left > right) alignment_direction = -1;  // Stronger left contact requests a counterclockwise shift.
        }
        if (!(alignment_direction > 0 ? Motor_Clockwise(P7_ALIGN_DUTY)
                                      : Motor_Counterclockwise(P7_ALIGN_DUTY))) {
            Fail_Run("Motor Err ");
            return;
        }
        Set_State(POSTER_ALIGN_ADJUST, now);
        return;
    }
    if (!confirming_black) {
        confirming_black = TRUE;
        black_started = now;
    }
    if (now - black_started < P7_ALIGN_CONFIRM_MS) return;  // A single passing pair is not enough.

    Set_State(POSTER_TRAVEL_WAIT, now);    // Leave the aligned car stopped so the TA can verify the turn.
}

// Bound each fine-alignment pivot, then stop and confirm both detectors again.
static void Alignment_Adjust_Process(unsigned long now) {
    unsigned int left;
    unsigned int right;

    if (now - alignment_started >= P7_ALIGN_TOTAL_TIMEOUT_MS) {  // One shared limit prevents endless alignment attempts.
        Fail_Run("Align Err ");
        return;
    }
    if (now - state_started >= P7_ALIGN_ADJUST_MS) {  // Stop each pulse on time even if no new pair arrives.
        Motor_Stop();
        Set_State(POSTER_ALIGN_CHECK, now);
        return;
    }
    if (!Read_Fresh_Detectors(now, &left, &right)) return;  // Keep sensor freshness checks without blocking.
    if (left >= P7_ALIGN_BLACK_LEVEL && right >= P7_ALIGN_BLACK_LEVEL) {
        Motor_Stop();
        Set_State(POSTER_ALIGN_CHECK, now);
    }
}

// Reset PD history each time motion starts after a required inspection pause.
static void Resume_Follow(Poster_State next, unsigned long now) {
    Steering_Reset(now);
    if (!Motor_Forward(RIGHT_FORWARD_BASE, LEFT_FORWARD_BASE)) {
        Fail_Run("Motor Err ");
        return;
    }
    Set_State(next, now);
}

// Only the circle phase accepts exit. The operator waits for the TA to count two laps.
unsigned char Movement_Exit(unsigned long now, unsigned char clockwise) {
    if (movement_state != POSTER_CIRCLE) return FALSE;
    Motor_Stop();                         // Brake before switching from following to an outward pivot.
    P2OUT &= ~IR_LED;
    Sensors_Set_Sampling(FALSE);          // Exit is timed and needs no detector feedback.
    exit_clockwise = clockwise;
    exit_turn_ms = clockwise ? POSTER_EXIT_CW_MS : POSTER_EXIT_CCW_MS;
    Set_State(POSTER_EXIT_WAIT, now);
    return TRUE;
}

// Keep steering fault labels actionable during bench and course testing.
static void Follow_Line(unsigned long now) {
    switch (Steering_Process(now)) {
        case STEERING_OK: break;
        case STEERING_ADC_STALE: Fail_Run("ADC Error "); break;
        case STEERING_LATE: Fail_Run("Timing Err"); break;
        case STEERING_MOTOR_FAULT: Fail_Run("Motor Err "); break;
        default: Fail_Run("Line Lost "); break;
    }
}

void Movement_Process(unsigned long now) {
    switch (movement_state) {
        case POSTER_ENTRY:
            if (now - state_started >= entry_duration) Enable_Detectors(now);
            break;
        case POSTER_IR_SETTLE:
            if (now - state_started < P7_EMITTER_SETTLE_MS) break;
            last_adc = now;               // Give the first detector pair a full freshness window.
            if (!Motor_Forward(RIGHT_FORWARD_BASE, LEFT_FORWARD_BASE)) Fail_Run("Motor Err ");
            else Set_State(POSTER_APPROACH, now);
            break;
        case POSTER_APPROACH: Approach_Process(now); break;
        case POSTER_ADVANCE: Approach_Advance_Process(now); break;
        case POSTER_INTERCEPT:
            if (now - state_started < POSTER_INSPECTION_MS) break;
            left_initial_contact = FALSE; // Require the sweep to leave initial contact before accepting alignment.
            confirming_black = FALSE;     // Discard any confirmation from a previous poster attempt.
            last_adc = alignment_started = now;
            alignment_direction = turn_clockwise ? 1 : -1;
            if (!(turn_clockwise ? Motor_Clockwise(P7_ALIGN_DUTY) : Motor_Counterclockwise(P7_ALIGN_DUTY)))
                Fail_Run("Motor Err ");
            else Set_State(POSTER_ALIGN, now);
            break;
        case POSTER_ALIGN: Align_Process(now); break;
        case POSTER_ALIGN_ADJUST: Alignment_Adjust_Process(now); break;
        case POSTER_ALIGN_CHECK: Confirm_Alignment(now); break;
        case POSTER_TRAVEL_WAIT:
            if (now - state_started >= POSTER_INSPECTION_MS) Resume_Follow(POSTER_TRAVEL, now);
            break;
        case POSTER_TRAVEL:
            if (now - state_started >= POSTER_TO_CIRCLE_MS) {
                Motor_Stop();
                Set_State(POSTER_CIRCLE_WAIT, now); // Show BL Circle during the inspection pause.
                break;
            }
            Follow_Line(now);
            break;
        case POSTER_CIRCLE_WAIT:
            if (now - state_started >= POSTER_INSPECTION_MS) Resume_Follow(POSTER_CIRCLE, now);
            break;
        case POSTER_CIRCLE:
            Follow_Line(now); // Keep following until the TA-approved exit.
            break;
        case POSTER_EXIT_WAIT:
            if (now - state_started < POSTER_INSPECTION_MS) break;
            if (!(exit_clockwise ? Motor_Clockwise(POSTER_EXIT_TURN_DUTY) : Motor_Counterclockwise(POSTER_EXIT_TURN_DUTY)))
                Fail_Run("Motor Err ");
            else Set_State(POSTER_EXIT_TURN, now);
            break;
        case POSTER_EXIT_TURN:
            if (now - state_started >= exit_turn_ms) {
                Motor_Stop();
                Set_State(POSTER_EXIT_SETTLE, now);
            }
            break;
        case POSTER_EXIT_SETTLE:
            if (now - state_started < DRIVE_SETTLE_MS) break; // Allow polarity reversal before driving away.
            if (!Motor_Forward(RIGHT_FORWARD_BASE, LEFT_FORWARD_BASE)) Fail_Run("Motor Err ");
            else Set_State(POSTER_EXIT_DRIVE, now);
            break;
        case POSTER_EXIT_DRIVE:
            if (now - state_started >= POSTER_EXIT_DRIVE_MS) {
                Motor_Stop();             // End the run without needing any further TCP command.
                Set_State(POSTER_EXIT_PAUSE, now);
            }
            break;
        case POSTER_EXIT_PAUSE:
            if (now - state_started >= POSTER_INSPECTION_MS) Set_State(POSTER_DONE, now);
            break;
        default: break;
    }
}

Poster_State Movement_Status(void) { return movement_state; }

// Keep all required poster event messages on the top LCD row.
const char *Movement_Label(void) {
    switch (movement_state) {
        case POSTER_INTERCEPT: return "Intercept ";
        case POSTER_ALIGN:
        case POSTER_ALIGN_ADJUST:
        case POSTER_ALIGN_CHECK:
        case POSTER_TRAVEL_WAIT: return "BL Turn   ";
        case POSTER_TRAVEL: return "BL Travel ";
        case POSTER_CIRCLE_WAIT:
        case POSTER_CIRCLE: return "BL Circle ";
        case POSTER_EXIT_WAIT:
        case POSTER_EXIT_TURN:
        case POSTER_EXIT_SETTLE:
        case POSTER_EXIT_DRIVE:
        case POSTER_EXIT_PAUSE: return "BL Exit   ";
        case POSTER_DONE: return "BL Stop   ";
        case POSTER_ERROR: return fault_label;
        default: return "BL Start  ";
    }
}
