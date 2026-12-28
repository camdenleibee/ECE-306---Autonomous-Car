#include "msp430.h"
#include "Include/macros.h"
#include "Include/ports.h"
#include "Include/project7_config.h"
#include "Include/project_time.h"
#include "Include/sensors.h"
#include "Include/motors.h"
#include "Include/steering.h"
#include "Include/movement.h"

extern volatile unsigned char DAC_ready;  // Command-ramp complete, not measured motor voltage.

static unsigned char seq_active;  // Only the foreground route owns this flag.

static Movement_State movement_state;
static Movement_Fault movement_fault;
static unsigned long state_started;  // Start of the current route step.
static unsigned long run_started;  // Whole-run display clock.
static unsigned long frozen_elapsed;  // Saved display time after stopping.
static unsigned long follow_started;  // Only circle following counts toward the lap timer.
static unsigned long last_adc;  // Last fresh pair accepted by approach/alignment.
static unsigned int last_sequence;  // ADC publication already consumed.
static unsigned char clock_running;  // Whether the LCD elapsed time should keep advancing.
static unsigned char left_initial_contact;  // Means LEFT the initial contact, not the left detector.
static unsigned char confirming_black;  // Whether the stopped stable-black interval has started.
static unsigned long alignment_started;  // One deadline for the initial sweep plus all adjustment pulses.
static int alignment_direction;  // Last useful adjustment direction; retain it when both readings are weak.
static unsigned long black_started;  // Start of continuous observed near-black confirmation.

// ==================== SHARED ROUTE STATE AND STOP HANDLING ====================

// Each transition starts a new local timer; overall run/follow/alignment timers are separate.
static void Set_State(Movement_State next, unsigned long now) {
    movement_state = next;
    state_started = now;
}

// One stopped exit for completion, SW1 stop, or fault; keep elapsed time for the LCD.
static void Finish_Run(Movement_State next, Movement_Fault fault, unsigned long now) {
    Motor_Stop();
    P2OUT &= ~IR_LED;  // All normal/fault exits also switch the emitter off.
    if (clock_running) frozen_elapsed = now - run_started;
    clock_running = FALSE;
    seq_active = FALSE;
    movement_fault = fault;
    if (fault != P7_FAULT_NONE) P1OUT |= RED_LED;
    Set_State(next, now);
}

// Boot with motors off and require sensor calibration before SW1 can start a run.
void Movement_Init(void) {
    unsigned long now = Time_Now();

    Motor_Stop();
    seq_active = FALSE;
    clock_running = FALSE;
    frozen_elapsed = 0;
    movement_fault = P7_FAULT_NONE;
    Calibration_Start(now);
    Set_State(P7_CALIBRATING, now);
}

// Accept each ADC pair once; a frozen stream stops the route instead of reusing old data.
static unsigned char Read_Fresh_Detectors(unsigned long now, unsigned int *left,
                                          unsigned int *right) {
    Sensor_Readings readings;

    Sensors_Read(&readings);
    if (readings.sequence == last_sequence) {  // Repeated readings do not prove fresh or stable contact.
        if (now - last_adc >= P7_ADC_TIMEOUT_MS)
            Finish_Run(P7_ERROR, P7_FAULT_ADC, now);
        return FALSE;
    }
    last_sequence = readings.sequence;
    last_adc = now;
    Sensors_Normalize(&readings, left, right);
    return TRUE;
}

// Enable IR, clear the previous result, and start the existing startup wait.
static void Begin_Run(unsigned long now) {
    Sensor_Readings readings;

    Motor_Stop();
    P1OUT &= ~RED_LED;
    P2OUT |= IR_LED;
    Sensors_Read(&readings);
    last_sequence = readings.sequence;
    last_adc = now;
    run_started = now;
    frozen_elapsed = 0;
    clock_running = TRUE;
    seq_active = TRUE;
    movement_fault = P7_FAULT_NONE;
    Set_State(P7_START_WAIT, now);
}

// Initial alignment pivot; direction and duty come from the unchanged configuration.
static unsigned char Spin_Along_Circle(void) {
#if P7_TRAVEL_CLOCKWISE
    return Motor_Clockwise(P7_ALIGN_DUTY);
#else
    return Motor_Counterclockwise(P7_ALIGN_DUTY);
#endif
}

// Final inward pivot; this is timed, not sensor-guided.
static unsigned char Spin_Inward(void) {
    return P7_TRAVEL_CLOCKWISE ? Motor_Clockwise(P7_EXIT_DUTY)
                               : Motor_Counterclockwise(P7_EXIT_DUTY);
}

// ==================== 1. STARTUP AND APPROACH ====================

// Keep wheels stopped until both the startup delay and DAC command ramp have finished.
static void Wait_Process(unsigned long now) {
    if (!DAC_ready) {
        if (now - state_started >= P7_DAC_TIMEOUT_MS) Finish_Run(P7_ERROR, P7_FAULT_DAC, now);
        return;
    }
    if (now - state_started >= P7_START_WAIT_MS) {
        if (!Motor_Forward(RIGHT_FORWARD_BASE, LEFT_FORWARD_BASE)) {
            Finish_Run(P7_ERROR, P7_FAULT_MOTOR, now);
            return;
        }
        Set_State(P7_APPROACH, now);
    }
}

// Drive on the existing forward command until either detector reaches tape.
static void Approach_Process(unsigned long now) {
    unsigned int left;
    unsigned int right;

    if (now - state_started >= P7_APPROACH_TIMEOUT_MS) {
        Finish_Run(P7_ERROR, P7_FAULT_APPROACH, now);
        return;
    }
    if (!Read_Fresh_Detectors(now, &left, &right)) return;  // Keep sensor freshness checks without blocking.
    if (left >= P7_BLACK_LEVEL || right >= P7_BLACK_LEVEL) {  // Both-white differences do not reliably identify a direction.
        Set_State(P7_APPROACH_ADVANCE, now);
    }
}

// Continue briefly after first tape contact to move the wheel pivot closer to the tape.
static void Approach_Advance_Process(unsigned long now) {
    unsigned int left;
    unsigned int right;

    if (now - state_started >= P7_APPROACH_ADVANCE_MS) {  // Sensor transitions must not restart or extend this overrun.
        Motor_Stop();
        Set_State(P7_INTERCEPT_WAIT, now);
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
        Set_State(P7_FOLLOW_WAIT, now);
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
        Set_State(P7_FOLLOW_WAIT, now);
    }
}

// Check alignment while stopped; use a small adjustment pulse if contact is not stable.
static void Confirm_Alignment(unsigned long now) {
    unsigned int left;
    unsigned int right;

    if (now - alignment_started >= P7_ALIGN_TOTAL_TIMEOUT_MS) {  // One shared limit prevents endless alignment attempts.
        Finish_Run(P7_ERROR, P7_FAULT_ALIGN, now);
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
            Finish_Run(P7_ERROR, P7_FAULT_MOTOR, now);
            return;
        }
        Set_State(P7_ALIGN_ADJUST, now);
        return;
    }
    if (!confirming_black) {
        confirming_black = TRUE;
        black_started = now;
    }
    if (now - black_started < P7_ALIGN_CONFIRM_MS) return;  // A single passing pair is not enough.

    Steering_Reset(now);  // PD starts only after stopped alignment has been confirmed.
    if (!Motor_Forward(RIGHT_FORWARD_BASE, LEFT_FORWARD_BASE)) {
        Finish_Run(P7_ERROR, P7_FAULT_MOTOR, now);
        return;
    }
    follow_started = now;
    Set_State(P7_FOLLOW, now);
}

// Bound each fine-alignment pivot, then stop and return to confirmation.
static void Alignment_Adjust_Process(unsigned long now) {
    unsigned int left;
    unsigned int right;

    if (now - alignment_started >= P7_ALIGN_TOTAL_TIMEOUT_MS) {  // One shared limit prevents endless alignment attempts.
        Finish_Run(P7_ERROR, P7_FAULT_ALIGN, now);
        return;
    }
    if (now - state_started >= P7_ALIGN_ADJUST_MS) {  // Stop each pulse on time even if no new pair arrives.
        Motor_Stop();
        Set_State(P7_FOLLOW_WAIT, now);
        return;
    }
    if (!Read_Fresh_Detectors(now, &left, &right)) return;  // Keep sensor freshness checks without blocking.
    if (left >= P7_ALIGN_BLACK_LEVEL && right >= P7_ALIGN_BLACK_LEVEL) {
        Motor_Stop();
        Set_State(P7_FOLLOW_WAIT, now);
    }
}

// ==================== 3. CIRCLE FOLLOWING ====================

// Enforce the timed following duration; steering.c alone handles PD and line-loss recovery.
static void Follow_Process(unsigned long now) {
    Steering_Result result;

    if (now - follow_started >= (unsigned long)P7_LAP_TIME_MS * P7_LAP_COUNT) {  // Wall-clock following time includes recovery pauses.
        Motor_Stop();
        Set_State(P7_EXIT_WAIT, now);
        return;
    }
    result = Steering_Process(now);  // Normal PD or emergency recovery; neither runs during initial alignment.
    if (result != STEERING_OK) {
        Movement_Fault fault = P7_FAULT_LINE;  // Translate steering results into the existing LCD fault labels.
        if (result == STEERING_ADC_STALE) fault = P7_FAULT_ADC;
        if (result == STEERING_LATE) fault = P7_FAULT_CONTROL;
        if (result == STEERING_MOTOR_FAULT) fault = P7_FAULT_MOTOR;
        Finish_Run(P7_ERROR, fault, now);
    }
}

// ==================== 4. INWARD TURN AND CENTER DRIVE ====================

// End the fixed inward pivot and pause before switching both wheels back to forward.
static void Exit_Turn_Process(unsigned long now) {
    if (now - state_started >= P7_EXIT_TURN_MS) {
        Motor_Stop();
        Set_State(P7_CENTER_WAIT, now);
    }
}

// Stop after the final forward interval; there is no center-position or distance sensor.
static void Center_Process(unsigned long now) {
    if (now - state_started >= P7_CENTER_DRIVE_MS)
        Finish_Run(P7_DONE, P7_FAULT_NONE, now);
}

// ==================== ROUTE DISPATCH AND BUTTONS ====================

// Dispatch one route step without blocking; alignment finishes before PD following begins.
static void Route_Process(unsigned long now) {
    switch (movement_state) {
        case P7_START_WAIT: Wait_Process(now); break;
        case P7_APPROACH: Approach_Process(now); break;
        case P7_APPROACH_ADVANCE: Approach_Advance_Process(now); break;
        case P7_INTERCEPT_WAIT:  // The approach has already stopped both wheels.
            if (now - state_started >= P7_INTERCEPT_PAUSE_MS) {
                left_initial_contact = FALSE;
                last_adc = now;
                if (!Spin_Along_Circle()) Finish_Run(P7_ERROR, P7_FAULT_MOTOR, now);
                else {
                    alignment_started = now;
                    alignment_direction = P7_TRAVEL_CLOCKWISE ? 1 : -1;
                    Set_State(P7_ALIGN, now);
                }
            }
            break;
        case P7_ALIGN: Align_Process(now); break;
        case P7_ALIGN_ADJUST: Alignment_Adjust_Process(now); break;
        case P7_FOLLOW_WAIT: Confirm_Alignment(now); break;
        case P7_FOLLOW: Follow_Process(now); break;

        case P7_EXIT_WAIT:  // Stopped interval before a polarity-changing pivot.
            if (now - state_started >= P7_SETTLE_MS) {
                if (!Spin_Inward()) Finish_Run(P7_ERROR, P7_FAULT_MOTOR, now);
                else Set_State(P7_EXIT_TURN, now);
            }
            break;
        case P7_EXIT_TURN: Exit_Turn_Process(now); break;
        case P7_CENTER_WAIT:  // Stopped interval before the reversed wheel returns to forward.
            if (now - state_started >= P7_SETTLE_MS) {
                if (!Motor_Forward(RIGHT_FORWARD_BASE, LEFT_FORWARD_BASE))
                    Finish_Run(P7_ERROR, P7_FAULT_MOTOR, now);
                else Set_State(P7_CENTER_DRIVE, now);
            }
            break;
        case P7_CENTER_DRIVE: Center_Process(now); break;
        default: Finish_Run(P7_ERROR, P7_FAULT_CONTROL, now); break;
    }
}

// Main-loop entry: SW1 starts/stops; SW2 calibrates only while stopped.
void Movement_Process(unsigned char start, unsigned char action) {
    unsigned long now = Time_Now();

    if (start && seq_active) {  // The ISR already stops drive; finish the foreground route too.
        Finish_Run(P7_DONE, P7_FAULT_NONE, now);
        return;
    }
    if (seq_active) {
        Route_Process(now);
        return;
    }
    if (movement_state == P7_CALIBRATING) {
        Calibration_Process(now, action);
        if (Calibration_Ready()) Set_State(P7_READY, now);
        return;
    }
    if (action) {  // SW2 recalibrates while stopped; it never teaches route durations.
        Calibration_Start(now);
        Set_State(P7_CALIBRATING, now);
    } else if (start && Calibration_Ready()) {
        Begin_Run(now);
    }
}
// ==================== LCD STATUS ====================

// LCD accessors keep display code from changing route state.
Movement_State Movement_Status(void) { return movement_state; }
Movement_Fault Movement_Error(void) { return movement_fault; }

// Show live elapsed run time while moving, or the saved duration after stopping.
unsigned long Movement_Elapsed(void) {
    unsigned long elapsed = clock_running ? Time_Now() - run_started : frozen_elapsed;
    return elapsed > P7_DISPLAY_MAX_MS ? P7_DISPLAY_MAX_MS : elapsed;
}

// LCD labels two timed intervals; it does not detect physical revolutions.
unsigned char Movement_Lap_Number(void) {
    unsigned long now = Time_Now();

    return (now - follow_started < P7_LAP_TIME_MS) ? 1 : 2;  // Time estimate, not measured lap count.
}
