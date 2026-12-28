#include "msp430.h"
#include "Include/macros.h"
#include "Include/ports.h"
#include "Include/project7_config.h"
#include "Include/project_time.h"
#include "Include/sensors.h"
#include "Include/motors.h"
#include "Include/steering.h"
#include "Include/movement.h"

extern volatile unsigned char DAC_ready;                                // DAC startup command ramp complete; this does NOT measure the physical motor supply.

volatile unsigned char seq_active;                                      // TRUE while the route runs; another SW1 press then means STOP.
volatile unsigned char motion_state;                                    // Legacy compatibility variable; the P7 route uses movement_state instead.

static Movement_State movement_state;                                   // Current high-level route step; only its handler runs on each pass.
static Movement_Fault movement_fault;                                   // Latched stop reason read by the LCD.
static unsigned long state_started;                                     // Millisecond timestamp of the latest route-state transition.
static unsigned long run_started;                                       // SW1 start time for the displayed total run duration.
static unsigned long frozen_elapsed;                                    // Saved elapsed duration after stopping so the displayed timer freezes.
static unsigned long follow_started;                                    // Start of circle following; approach and alignment do not consume lap time.
static unsigned long last_adc;                                          // Last time this route handler accepted a new detector pair.
static unsigned int last_sequence;                                      // ADC publication version last consumed by approach/alignment.
static unsigned char clock_running;                                     // Select live elapsed time or the saved stopped duration.
static unsigned char left_initial_contact;                              // TRUE means the car has LEFT the original tape contact; this is not a left-detector flag.
static unsigned char confirming_black;                                  // TRUE while stopped readings are continuously passing the near-black test.
static unsigned long alignment_started;                                 // One deadline spans the first pivot, settling, and every correction pulse.
static int alignment_direction;                                         // Last alignment correction: +1 right/CW, -1 left/CCW.
static unsigned long black_started;                                     // Start of the current uninterrupted observed near-black confirmation interval.

// Internal route helper. Select a new high-level state and reset its entry timestamp; it does not
// start or stop motors itself.
static void Set_State(Movement_State next, unsigned long now) {
    movement_state = next;                                              // Select the next route handler.
    state_started = now;                                                // Restart that state's elapsed-time reference.
}

// Common completion/fault/user-stop exit. Remove wheel drive first, disable IR, freeze elapsed
// time, latch the fault if any, and make the route inactive.
static void Finish_Run(Movement_State next, Movement_Fault fault, unsigned long now) {
    Motor_Stop();                                                       // Remove drive through the guarded output layer; the chassis can still coast.
    P2OUT &= ~IR_LED;                                                   // Turn off the emitter when ending the run; stopped raw readings will change.
    if (clock_running) frozen_elapsed = now - run_started;              // Save total duration only if a run clock was active.
    clock_running = FALSE;                                              // Freeze the LCD time after this stop.
    seq_active = FALSE;                                                 // Prevent any more active-route motor requests until a new start.
    movement_fault = fault;                                             // Retain the reason for stopping for the LCD.
    if (fault != P7_FAULT_NONE) P1OUT |= RED_LED;                       // Light the red LED for a fault, not an ordinary completion.
    Set_State(next, now);                                               // Publish the terminal READY/DONE/ERROR-related state and timestamp.
}

// Called once from main after hardware setup. Leave motors off and start the existing SW2
// calibration workflow before any route can begin.
void Movement_Init(void) {
    unsigned long now = Time_Now();                                     // Read a consistent 32-bit millisecond timestamp maintained by B1.

    Motor_Stop();                                                       // Remove drive through the guarded output layer; the chassis can still coast.
    seq_active = FALSE;                                                 // Prevent any more active-route motor requests until a new start.
    motion_state = 0;                                                   // Reset the unused legacy motion state for compatibility.
    clock_running = FALSE;                                              // Freeze the LCD time after this stop.
    frozen_elapsed = 0;                                                 // Clear the previous displayed duration.
    movement_fault = P7_FAULT_NONE;                                     // Clear the previous route fault.
    Calibration_Start(now);                                             // Enter emitter-off calibration; SW2 will capture ambient, white, and black.
    Set_State(P7_CALIBRATING, now);                                     // Wait for calibration rather than permitting motion with uncalibrated detectors.
}

// Used by approach and alignment. Return TRUE only for a new, consistently captured calibrated
// detector pair; return FALSE while waiting, and stop the route if the ADC stream freezes.
static unsigned char Read_Fresh_Detectors(unsigned long now, unsigned int *left,
                                          unsigned int *right) {
    Sensor_Readings readings;                                           // Local snapshot of the raw left/right detector pair and its publication version.

    Sensors_Read(&readings);                                            // Copy a consistent raw pair and version while briefly protecting against ADC ISR updates.
    if (readings.sequence == last_sequence) {                           // No new detector pair has been published; do not count repeated data as confirmation.
        if (now - last_adc >= P7_ADC_TIMEOUT_MS)                        // Check how long the detector publication stream has been unchanged.
            Finish_Run(P7_ERROR, P7_FAULT_ADC, now);                    // Stop the route and report ERR ADC if measurements freeze.
        return FALSE;                                                   // Report that no usable result or accepted command is available to the caller.
    }
    last_sequence = readings.sequence;                                  // Consume this pair's version so the next check requires another publication.
    last_adc = now;                                                     // Refresh the detector timestamp only when a new pair is observed.
    Sensors_Normalize(&readings, left, right);                          // Convert each detector using its own white/black calibration into 0..1000.
    return TRUE;                                                        // Report a successfully accepted result or command.
}

// Called after an accepted SW1 start with valid calibration. Keep motors stopped, enable IR, clear
// stopped faults, and initialize the run clock and startup state.
static void Begin_Run(unsigned long now) {
    Sensor_Readings readings;                                           // Local snapshot of the raw left/right detector pair and its publication version.

    Motor_Stop();                                                       // Remove drive through the guarded output layer; the chassis can still coast.
    Motor_Clear_Fault();                                                // Allow a new run only after the motors have been stopped.
    P1OUT &= ~RED_LED;                                                  // Clear the previous fault indicator before starting.
    P2OUT |= IR_LED;                                                    // Illuminate the tape during approach, alignment, and following.
    Sensors_Read(&readings);                                            // Copy a consistent raw pair and version while briefly protecting against ADC ISR updates.
    last_sequence = readings.sequence;                                  // Consume this pair's version so the next check requires another publication.
    last_adc = now;                                                     // Refresh the detector timestamp only when a new pair is observed.
    run_started = now;                                                  // Start the total-run stopwatch when SW1 is accepted.
    frozen_elapsed = 0;                                                 // Clear the previous displayed duration.
    clock_running = TRUE;                                               // Enable the live elapsed-time display.
    seq_active = TRUE;                                                  // Enable route processing and make another SW1 request an emergency user stop.
    movement_fault = P7_FAULT_NONE;                                     // Clear the previous route fault.
    Set_State(P7_START_WAIT, now);                                      // Begin the nonblocking startup/DAC-ready wait.
}

// Start the lower-duty initial alignment pivot in the configured travel direction. Return FALSE if
// the guarded motor layer refuses the command.
static unsigned char Spin_Along_Circle(void) {
#if P7_TRAVEL_CLOCKWISE
    return Motor_Clockwise(P7_ALIGN_DUTY);                              // Initial clockwise pivot: right reverse, left forward, using the reduced alignment duty.
#else
    return Motor_Counterclockwise(P7_ALIGN_DUTY);                       // Mirror the initial pivot when counterclockwise travel is configured.
#endif
}

// Start the fixed final pivot using the configured circle direction rather than recovery votes. Its
// physical angle depends on the separately configured duration and motor conditions.
static unsigned char Spin_Inward(void) {
    return P7_TRAVEL_CLOCKWISE ? Motor_Clockwise(P7_EXIT_DUTY)          // For clockwise circle travel, request a clockwise inward pivot.
                               : Motor_Counterclockwise(P7_EXIT_DUTY);  // For counterclockwise travel, request the opposite inward pivot.
}

// Called in START_WAIT. Require DAC command-ramp completion and the startup delay before forward
// approach; return promptly so ADC, buttons, and display keep running.
static void Wait_Process(unsigned long now) {
    if (!DAC_ready) {                                                   // Keep motors stopped until the startup command ramp reports completion.
        if (now - state_started >= P7_DAC_TIMEOUT_MS) Finish_Run(P7_ERROR, P7_FAULT_DAC, now);// Stop with ERR DAC if startup takes longer than its configured deadline.
        return;                                                         // Return promptly to the caller; later main-loop passes continue the work.
    }
    if (now - state_started >= P7_START_WAIT_MS) {                      // Require at least the one-second startup interval before driving.
        if (!Motor_Forward(RIGHT_FORWARD_BASE, LEFT_FORWARD_BASE)) {    // Request both forward baselines through the motor safety layer.
            Finish_Run(P7_ERROR, P7_FAULT_MOTOR, now);                  // Remove drive and latch ERR MOTOR if the guarded command is rejected.
            return;                                                     // Return promptly to the caller; later main-loop passes continue the work.
        }
        Set_State(P7_APPROACH, now);                                    // Begin monitoring the sensors while forward hardware PWM continues.
    }
}

// Called while driving from inside the circle. First black contact starts a short forward
// overrun so the wheel pivot can move closer to the tape before the car stops and rotates.
static void Approach_Process(unsigned long now) {
    unsigned int left;                                                  // Normalized left detector value used by this handler.
    unsigned int right;                                                 // Normalized right detector value used by this handler.

    if (now - state_started >= P7_APPROACH_TIMEOUT_MS) {                // Bound forward searching so failure to find tape cannot drive forever.
        Finish_Run(P7_ERROR, P7_FAULT_APPROACH, now);                   // Stop with ERR FIND when no contact is detected before the deadline.
        return;                                                         // Return promptly to the caller; later main-loop passes continue the work.
    }
    if (!Read_Fresh_Detectors(now, &left, &right)) return;              // Wait for a fresh calibrated detector pair or allow the helper to stop on stale data.
    if (left >= P7_BLACK_LEVEL || right >= P7_BLACK_LEVEL) {               // First detector contact starts the fixed forward overrun.
        Set_State(P7_APPROACH_ADVANCE, now);                              // Keep the existing forward PWM running; record the overrun start time.
    }
}

// Continue the EXISTING forward command for a short fixed duration after first tape contact.
// The front sensors reach tape before the wheel pivot; this moves the pivot closer before turning.
static void Approach_Advance_Process(unsigned long now) {
    unsigned int left;                                                   // Fresh normalized pair is checked only for ADC health during this timed overrun.
    unsigned int right;                                                  // Black/white transitions must NOT restart or extend the overrun timer.

    if (now - state_started >= P7_APPROACH_ADVANCE_MS) {                  // Stop on time even if no further ADC pair is published.
        Motor_Stop();                                                   // Remove forward drive; the chassis may still coast.
        Set_State(P7_INTERCEPT_WAIT, now);                               // Preserve the existing stopped pause and reversal protection before alignment.
        return;
    }
    if (!Read_Fresh_Detectors(now, &left, &right)) return;                 // A stale ADC stream still stops the route; sensor changes do not cancel the timed advance.
}

// Initial sensor-guided pivot. After leaving the first contact, stop on both near-black.
// A missed contact ends this continuous sweep and enters small stopped-rechecked adjustments.
static void Align_Process(unsigned long now) {
    unsigned int left;                                                   // Normalized left detector, 0..1000.
    unsigned int right;                                                  // Normalized right detector, 0..1000.

    if (now - state_started >= P7_ALIGN_TIMEOUT_MS) {                     // Do not continue full uninterrupted sweeps indefinitely.
        Motor_Stop();                                                   // Stop before switching to short fine-adjustment pulses.
        confirming_black = FALSE;                                       // No stopped position has been confirmed yet.
        Set_State(P7_FOLLOW_WAIT, now);                                  // Try fine adjustment instead of immediately reporting ERR ALIGN.
        return;
    }
    if (!Read_Fresh_Detectors(now, &left, &right)) return;                 // Require a newly published calibrated pair.
    if (!left_initial_contact) {                                        // Do not confuse the original approach contact with a completed turn.
        if (left <= P7_WHITE_LEVEL || right <= P7_WHITE_LEVEL)            // Either sensor seeing white arms the next both-black contact.
            left_initial_contact = TRUE;                                // Means LEFT the contact; not a left-detector flag.
        return;
    }
    if (left >= P7_ALIGN_BLACK_LEVEL && right >= P7_ALIGN_BLACK_LEVEL) {   // Both sensors have reached near-calibrated black.
        Motor_Stop();                                                   // Remove drive immediately; coasting can still change the position.
        confirming_black = FALSE;                                       // Restart stopped confirmation.
        Set_State(P7_FOLLOW_WAIT, now);                                  // Settle and recheck before forward following.
    }
}

// Called with motors stopped after the initial pivot or a short correction.
// Failed readings trigger a small left/right pulse instead of an immediate alignment error.
// One overall deadline still prevents endless motion if the tape cannot be found.
static void Confirm_Alignment(unsigned long now) {
    unsigned int left;                                                   // Current normalized left signal.
    unsigned int right;                                                  // Current normalized right signal.

    if (now - alignment_started >= P7_ALIGN_TOTAL_TIMEOUT_MS) {           // Include first pivot, pulses, and all stopped pauses in one deadline.
        Finish_Run(P7_ERROR, P7_FAULT_ALIGN, now);                        // A genuinely failed search must still stop safely.
        return;
    }
    if (now - state_started < P7_SETTLE_MS) return;                       // Let the chassis settle and preserve reversal dead time.
    if (!Read_Fresh_Detectors(now, &left, &right)) return;                 // A repeated ADC pair cannot prove stable position.
    if (left < P7_ALIGN_BLACK_LEVEL || right < P7_ALIGN_BLACK_LEVEL) {     // One or both sensors are no longer sufficiently over tape.
        confirming_black = FALSE;                                       // Reset the stable-black interval before moving.
        if (left >= P7_BLACK_LEVEL || right >= P7_BLACK_LEVEL) {          // Both-white differences are ambiguous; retain the last direction then.
            if (right > left) alignment_direction = 1;                   // Right has stronger tape signal: pivot slightly right.
            else if (left > right) alignment_direction = -1;             // Left has stronger tape signal: pivot slightly left.
        }
        if (!(alignment_direction > 0 ? Motor_Clockwise(P7_ALIGN_DUTY)    // Right correction: right reverse and left forward.
                                      : Motor_Counterclockwise(P7_ALIGN_DUTY))) { // Mirror the correction for a left shift.
            Finish_Run(P7_ERROR, P7_FAULT_MOTOR, now);                    // Do not suppress motor interlock faults.
            return;
        }
        Set_State(P7_ALIGN_ADJUST, now);                                 // Bound the correction pulse, then stop/recheck again.
        return;
    }
    if (!confirming_black) {                                            // First passing fresh pair in this stopped interval.
        confirming_black = TRUE;                                        // Begin observed stable-black timing.
        black_started = now;                                            // Any later failing pair resets this interval.
    }
    if (now - black_started < P7_ALIGN_CONFIRM_MS) return;                // Require 120 ms of fresh both-near-black observations.

    Steering_Reset(now);                                                // Seed PD from the verified current position.
    if (!Motor_Forward(RIGHT_FORWARD_BASE, LEFT_FORWARD_BASE)) {          // Start both wheels forward through the guarded output layer.
        Finish_Run(P7_ERROR, P7_FAULT_MOTOR, now);                        // Reject unsafe direction changes or a latched fault.
        return;
    }
    follow_started = now;                                                // Start the timed circle-following segment now, not during alignment.
    Set_State(P7_FOLLOW, now);                                           // Normal forward steering is always PD.
}

// Limit each fine-alignment pivot to 80 ms, stopping early if both sensors reach black.
// Every pulse returns to a stopped settle/recheck before another direction can be requested.
static void Alignment_Adjust_Process(unsigned long now) {
    unsigned int left;                                                   // Fresh normalized left signal when available.
    unsigned int right;                                                  // Fresh normalized right signal when available.

    if (now - alignment_started >= P7_ALIGN_TOTAL_TIMEOUT_MS) {           // Never extend the shared alignment deadline.
        Finish_Run(P7_ERROR, P7_FAULT_ALIGN, now);                        // Leave all motor drive off if adjustment cannot succeed.
        return;
    }
    if (now - state_started >= P7_ALIGN_ADJUST_MS) {                      // Bound pulse duration even without another ADC publication.
        Motor_Stop();                                                   // Make a small adjustment, not another continuous revolution.
        Set_State(P7_FOLLOW_WAIT, now);                                  // Settle before the next measurement-based decision.
        return;
    }
    if (!Read_Fresh_Detectors(now, &left, &right)) return;                 // Stale detector data remains a real safety fault.
    if (left >= P7_ALIGN_BLACK_LEVEL && right >= P7_ALIGN_BLACK_LEVEL) {   // End a pulse early when a useful contact is observed.
        Motor_Stop();                                                   // Avoid adding unnecessary rotation after the contact.
        Set_State(P7_FOLLOW_WAIT, now);                                  // Revalidate the position after coasting.
    }
}

// Called while following the circle. Enforce the fixed wall-clock following duration, otherwise
// service PD/emergency recovery and translate any steering fault into a stopped route fault.
static void Follow_Process(unsigned long now) {
    Steering_Result result;                                             // Status returned by PD or its emergency recovery.

    if (now - follow_started >= (unsigned long)P7_LAP_TIME_MS * P7_LAP_COUNT) { // End following after 21500*2=43000 ms, including recovery time; cast avoids a 16-bit product.
        Motor_Stop();                                                   // Remove drive through the guarded output layer; the chassis can still coast.
        Set_State(P7_EXIT_WAIT, now);                                   // Pause stopped before the final inward pivot.
        return;                                                         // Return promptly to the caller; later main-loop passes continue the work.
    }
    result = Steering_Process(now);                                     // Service PD and its sensor/control freshness checks without blocking.
    if (result != STEERING_OK) {                                        // Any steering fault ends the active route.
        Movement_Fault fault = P7_FAULT_LINE;                           // Default steering failure reason is a failed emergency line search.
        if (result == STEERING_ADC_STALE) fault = P7_FAULT_ADC;         // Translate stale detector data into the corresponding LCD fault.
        if (result == STEERING_LATE) fault = P7_FAULT_CONTROL;          // Translate a late steering task into a control fault.
        if (result == STEERING_MOTOR_FAULT) fault = P7_FAULT_MOTOR;     // Preserve the guarded motor-command failure reason.
        Finish_Run(P7_ERROR, fault, now);                               // Stop drive, disable IR, and freeze the display with the selected fault.
    }
}

// Called during the final inward pivot. Stop on the fixed duration and enter the stopped pause
// before center travel; no switch-based duration teaching remains.
static void Exit_Turn_Process(unsigned long now) {
    if (now - state_started >= P7_EXIT_TURN_MS) {                       // Stop the final pivot after its fixed 400 ms command duration.
        Motor_Stop();                                                   // Remove drive through the guarded output layer; the chassis can still coast.
        Set_State(P7_CENTER_WAIT, now);                                 // Remain stopped before returning the reversed wheel to forward.
    }
}

// Called during the final forward leg. Stop after the configured time; there is no distance or
// center-position sensor.
static void Center_Process(unsigned long now) {
    if (now - state_started >= P7_CENTER_DRIVE_MS)                      // End the final forward command after the fixed 2000 ms interval.
        Finish_Run(P7_DONE, P7_FAULT_NONE, now);                        // Complete the route or honor SW1 stop without latching an error.
}

// Dispatch the single current route handler. All waits are timestamp checks, not blocking delay
// loops; stopped states preserve reversal dead time.
static void Route_Process(unsigned long now) {
    switch (movement_state) {                                           // Run one route-state handler on this main-loop pass.
        case P7_START_WAIT: Wait_Process(now); break;                   // Check startup delay and DAC readiness while leaving other tasks responsive.
        case P7_APPROACH: Approach_Process(now); break;                 // Watch for the first tape contact while moving forward.
        case P7_APPROACH_ADVANCE: Approach_Advance_Process(now); break;   // Short forward overrun after first contact, then stop before pivoting.
        case P7_INTERCEPT_WAIT:                                         // Motors remain stopped after the initial tape contact.
            if (now - state_started >= P7_INTERCEPT_PAUSE_MS) {         // Wait the full four seconds before starting alignment.
                left_initial_contact = FALSE;                           // Require a new departure/reacquisition sequence for this alignment attempt.
                last_adc = now;                                         // Refresh the detector timestamp only when a new pair is observed.
                if (!Spin_Along_Circle()) Finish_Run(P7_ERROR, P7_FAULT_MOTOR, now);// Start the reduced-duty alignment pivot or stop on command rejection.
                else { alignment_started = now; alignment_direction = P7_TRAVEL_CLOCKWISE ? 1 : -1; Set_State(P7_ALIGN, now); }                          // Begin the alignment timeout only after the pivot command succeeds.
            }
            break;                                                      // End this state's work for the current call.
        case P7_ALIGN: Align_Process(now); break;                       // Watch the departure and both-near-black condition during the pivot.
        case P7_ALIGN_ADJUST: Alignment_Adjust_Process(now); break;       // Short fine-alignment pivot followed by another stopped check.
        case P7_FOLLOW_WAIT: Confirm_Alignment(now); break;             // Keep motors off while verifying the stopped sensor position.
        case P7_FOLLOW: Follow_Process(now); break;                     // Run PD/recovery and enforce the fixed overall following deadline.

        case P7_EXIT_WAIT:                                              // Stopped pause before the fixed inward pivot.
            if (now - state_started >= P7_SETTLE_MS) {                  // Preserve the stopped interval before changing motor polarity.
                if (!Spin_Inward()) Finish_Run(P7_ERROR, P7_FAULT_MOTOR, now); // Request the configured inward pivot through the motor interlocks.
                else Set_State(P7_EXIT_TURN, now);                      // Start measuring the fixed final-turn duration.
            }
            break;                                                      // End this state's work for the current call.
        case P7_EXIT_TURN: Exit_Turn_Process(now); break;               // Stop the pivot when its fixed timer expires.
        case P7_CENTER_WAIT:                                            // Stopped pause before forward travel toward the presumed center.
            if (now - state_started >= P7_SETTLE_MS) {                  // Preserve the stopped interval before changing motor polarity.
                if (!Motor_Forward(RIGHT_FORWARD_BASE, LEFT_FORWARD_BASE)) // Resume both wheels forward only through the guarded command layer.
                    Finish_Run(P7_ERROR, P7_FAULT_MOTOR, now);          // Remove drive and latch ERR MOTOR if the guarded command is rejected.
                else Set_State(P7_CENTER_DRIVE, now);                   // Start timing the final forward leg only after the command succeeds.
            }
            break;                                                      // End this state's work for the current call.
        case P7_CENTER_DRIVE: Center_Process(now); break;               // Finish the final timed forward leg.
        default: Finish_Run(P7_ERROR, P7_FAULT_CONTROL, now); break;    // Unexpected active state fails stopped rather than issuing an undefined command.
    }
}

// Main-loop entry point. SW1 starts/stops, SW2 calibrates only while stopped, active faults
// override the route, and successful foreground service renews the motor watchdog.
void Movement_Process(unsigned char start, unsigned char action) {
    unsigned long now = Time_Now();                                     // Read a consistent 32-bit millisecond timestamp maintained by B1.

    if (start && seq_active) {                                          // A second SW1 press stops an active run; it never restarts while moving.
        Finish_Run(P7_DONE, P7_FAULT_NONE, now);                        // Complete the route or honor SW1 stop without latching an error.
        return;                                                         // Return promptly to the caller; later main-loop passes continue the work.
    }
    if (seq_active) {                                                   // While running, service only the route, faults, and motor lease.
        if (Motor_Fault()) { Finish_Run(P7_ERROR, P7_FAULT_MOTOR, now); return; }// A latched motor fault overrides the route immediately.
        Route_Process(now);                                             // Advance the current route state without a blocking delay.
        if (seq_active) Motor_Keepalive();                              // Renew the independent motor watchdog only if route processing remains active.
        return;                                                         // Return promptly to the caller; later main-loop passes continue the work.
    }
    if (movement_state == P7_CALIBRATING) {                             // SW2 is interpreted as a calibration request only while idle/calibrating.
        Calibration_Process(now, action);                               // Advance ambient/white/black capture using the SW2 event and fresh ADC pairs.
        if (Calibration_Ready()) Set_State(P7_READY, now);              // Only a valid calibration makes SW1 motion start available.
        return;                                                         // Return promptly to the caller; later main-loop passes continue the work.
    }
    if (action) {                                                       // While stopped, SW2 starts a new calibration; no route timing is learned.
        Calibration_Start(now);                                         // Enter emitter-off calibration; SW2 will capture ambient, white, and black.
        Set_State(P7_CALIBRATING, now);                                 // Wait for calibration rather than permitting motion with uncalibrated detectors.
    } else if (start && Calibration_Ready()) {                          // Accept SW1 only when calibration is valid and no recalibration request won priority.
        Begin_Run(now);                                                 // Enable IR, clear stopped faults, and enter the startup wait.
    }
}
#define PWM_TEST_LEFT_DUTY  (15000)   // Change these two values between tests.
#define PWM_TEST_RIGHT_DUTY (45000)

// SW1 starts a one-second wait, then drives for 700 ms.
// Another SW1 press stops immediately. No alignment, sensors, PD, or reverse.
void PWM_Test_Process(unsigned char start) {
    static unsigned char phase = 0;  // 0=stopped, 1=start delay, 2=driving.
    static unsigned long started;
    unsigned long now = Time_Now();  // Existing nonblocking millisecond clock.

    if (start) {
        if (phase != 0) {
            Motor_Stop();           // SW1 stops either the wait or active drive.
            phase = 0;
            return;
        }

        if (!DAC_ready) return;     // Do not test before the supply-command ramp finishes.
        Motor_Stop();
        Motor_Clear_Fault();        // Clear a previous fault only while stopped.
        started = now;
        phase = 1;
    }

    if (Motor_Fault()) {
        Motor_Stop();               // Never renew drive after a motor/watchdog fault.
        phase = 0;
        return;
    }

    switch (phase) {
        case 1:
            if (now - started >= 1000) {
                if (!Motor_Forward(PWM_TEST_RIGHT_DUTY,
                                   PWM_TEST_LEFT_DUTY)) {
                    Motor_Stop();   // Preserve the existing motor interlocks.
                    phase = 0;
                    return;
                }
                started = now;
                phase = 2;
            }
            break;

        case 2:
            if (now - started >= 2000) {
                Motor_Stop();       // End the test automatically.
                phase = 0;
            } else {
                Motor_Keepalive();  // Keep the watchdog active while foreground runs.
            }
            break;

        default:
            break;
    }
}

Movement_State Movement_Status(void) { return movement_state; }         // LCD getter for the current route state.
Movement_Fault Movement_Error(void) { return movement_fault; }          // LCD getter for the latched stop reason.
// Display helper. Return live total elapsed time during a run or the frozen duration afterward; cap
// only the LCD representation.
unsigned long Movement_Elapsed(void) {
    unsigned long elapsed = clock_running ? Time_Now() - run_started : frozen_elapsed;// Use a live clock during a run and the saved duration after stopping.
    return elapsed > P7_DISPLAY_MAX_MS ? P7_DISPLAY_MAX_MS : elapsed;   // Clamp only the display value so its three-digit seconds field does not overflow.
}
// Display helper. Divide following into the first and second fixed time intervals; it does not
// detect completed physical revolutions.
unsigned char Movement_Lap_Number(void) {
    unsigned long now = Time_Now();                                     // Read a consistent 32-bit millisecond timestamp maintained by B1.

    return (now - follow_started < P7_LAP_TIME_MS) ? 1 : 2;             // Label the first/second timed interval; this does not count physical laps.
}
void Start_Sequence(void) { Movement_Process(TRUE, FALSE); }            // Legacy start wrapper; normal operation posts SW1 events through main.
void Sequence_Process(void) { Movement_Process(FALSE, FALSE); }         // Legacy service wrapper without a new button event.
