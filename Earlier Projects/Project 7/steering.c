#include "Include/macros.h"
#include "Include/project7_config.h"
#include "Include/sensors.h"
#include "Include/motors.h"
#include "Include/steering.h"

typedef enum {
    RECOVERY_NONE, RECOVERY_STOP, RECOVERY_TURN, RECOVERY_SETTLE        // PD active, stopped dead time, searching pivot, then stopped recheck.
} Recovery_State;

static unsigned long last_control;                                      // Time of the last steering service; enforces cadence and detects late foreground execution.
static unsigned long last_adc;                                          // Time a new detector pair was last accepted; detects a frozen ADC stream.
static unsigned long last_pd;                                           // Time of the last PD calculation; scales D when a sample arrives late.
static unsigned int last_sequence;                                      // Version of the last consumed detector pair; unchanged version means no fresh sample.

static int filtered_left;                                               // Smoothed normalized left signal, normally 0..1000.
static int filtered_right;                                              // Smoothed normalized right signal, normally 0..1000.
static int previous_error;                                              // Previous deadbanded difference error used by the D term.
static long previous_control;                                           // Last limited correction; bounds the next command's rate of change.
static unsigned char derivative_ready;                                  // FALSE suppresses D on startup or immediately after recovery.

static int last_line_direction;                                         // Last trusted correction sign: +1 right, -1 left; a recovery heuristic, not measured position.
static int recovery_direction;                                          // Search direction held fixed throughout this emergency attempt.
static unsigned long recovery_started;                                  // Start of the entire recovery deadline, including all stopped waits.
static unsigned long recovery_stopped;                                  // Time recovery last stopped; protects forward/reverse transitions.
static Recovery_State recovery_state;                                   // Emergency-search substate; independent of the route state in movement.c.

// Called by Apply_Correction. Clamp one signed PWM calculation before converting it to an unsigned
// motor command; numeric limits do not verify motor speed or stall safety.
static unsigned int Limit_Duty(long duty) {
    if (duty < P7_PWM_MIN) return P7_PWM_MIN;                           // Prevent PD from requesting duty below the configured floor; this does not prove the motor cannot stall.
    if (duty > P7_PWM_MAX) return P7_PWM_MAX;                           // Keep the requested duty below the hardware PWM period.
    return (unsigned int)duty;                                          // Convert the bounded signed calculation to the wheel-command type.
}

// Called by Follow_PD. Bound correction strength and change per update, slow only the appropriate
// forward wheel, and return whether the guarded motor layer accepted the request.
static unsigned char Apply_Correction(long control) {
    long right = RIGHT_FORWARD_BASE;                                    // Start each update from the calibrated right forward baseline, not the last reduced duty.
    long left = LEFT_FORWARD_BASE;                                      // Start from the left baseline so corrections do not accumulate into permanent slowdown.

    if (control > P7_MAX_CORRECTION) control = P7_MAX_CORRECTION;       // Cap rightward steering demand.
    if (control < -P7_MAX_CORRECTION) control = -P7_MAX_CORRECTION;     // Cap leftward steering demand.
    if (control > previous_control + P7_CORRECTION_STEP) control = previous_control + P7_CORRECTION_STEP;// Limit how fast the correction can increase in one update.
    if (control < previous_control - P7_CORRECTION_STEP) control = previous_control - P7_CORRECTION_STEP;// Limit how fast the correction can decrease or reverse sign.
    previous_control = control;                                         // Remember the applied limited correction, not the original unlimited PD request.

    if (control > 0) right -= control;                                  // Positive demand reduces right-wheel drive, curving right.
    else left += control;                                               // A negative demand reduces left-wheel drive, curving left; neither wheel reverses.
    return Motor_Forward(Limit_Duty(right), Limit_Duty(left));          // Clamp both duties and use the guarded motor layer; FALSE means the command was rejected.
}

// Called by Steering_Process or successful recovery. Compute calibrated right-minus-left error,
// apply deadband, calculate elapsed-time-scaled P/D, and request limited forward steering.
static unsigned char Follow_PD(unsigned long now) {
    int error = filtered_right - filtered_left - P7_DIFFERENCE_TARGET;  // Compare calibrated right/left balance against the selected target; positive error requests right steering.
    long derivative = 0;                                                // No derivative action until a valid previous sample exists.
    long control;                                                       // Wide signed PWM correction; permits both directions without unsigned underflow.

    if (error >= -P7_ERROR_DEADBAND && error <= P7_ERROR_DEADBAND) error = 0; // Ignore small position errors to reduce jitter; entering this band can still produce D action.
    if (derivative_ready && now != last_pd)                             // Require history and nonzero elapsed time before calculating error change.
        derivative = (long)(error - previous_error) * P7_CONTROL_MS / (long)(now - last_pd);// Scale signed error change to one nominal 10 ms interval; long arithmetic avoids 16-bit products.
    previous_error = error;                                             // Save this error for the next D calculation and diagnostic getter.
    last_pd = now;                                                      // Record the time of this actual PD calculation, not merely a main-loop call.
    derivative_ready = TRUE;                                            // The next calculation may use this sample as its history.

    control = ((long)P7_KP * error + (long)P7_KD * derivative) / P7_GAIN_DIVISOR;// Combine proportional position error and derivative trend; there is no integral term.
    return Apply_Correction(control);                                   // Apply magnitude/rate limits and issue forward-only wheel commands.
}

// Called once when confirmed alignment enters following. Seed filters from a consistent sensor
// snapshot, clear old PD history, and reset the emergency-search state.
void Steering_Reset(unsigned long now) {
    Sensor_Readings readings;                                           // Local snapshot of the raw left/right detector pair and its publication version.
    unsigned int left;                                                  // Normalized left detector value used by this handler.
    unsigned int right;                                                 // Normalized right detector value used by this handler.

    Sensors_Read(&readings);                                            // Copy a consistent raw pair and version while briefly protecting against ADC ISR updates.
    Sensors_Normalize(&readings, &left, &right);                        // Apply each sensor's own calibration and clamp its result to 0..1000.
    filtered_left = (int)left;                                          // Seed the filter with the current normalized left reading rather than old or zero history.
    filtered_right = (int)right;                                        // Seed the right filter from the same detector-pair snapshot.
    last_sequence = readings.sequence;                                  // Mark this published ADC pair as consumed.
    last_control = last_adc = last_pd = now;                            // Start all service/freshness/history clocks at this following reset.

    previous_error = 0;                                                 // Discard error from any previous run.
    previous_control = 0;                                               // Restart correction rate limiting from zero.
    derivative_ready = FALSE;                                           // Suppress derivative kick when beginning or resuming control.
    recovery_state = RECOVERY_NONE;                                     // Return control to normal PD following.
    last_line_direction = P7_TRAVEL_CLOCKWISE ? 1 : -1;                 // Use configured travel direction only when no trustworthy error has established a search side.
    recovery_direction = last_line_direction;                           // Copy the remembered side; later ambiguous readings do not flip this search.
}

// Called only after both normalized signals fall below the line-loss threshold. Stop immediately,
// freeze the remembered search direction, and start one bounded recovery attempt.
static void Begin_Recovery(unsigned long now) {
    Motor_Stop();                                                       // Remove drive through the guarded output layer; the chassis can still coast.
    recovery_direction = last_line_direction;                           // Copy the remembered side; later ambiguous readings do not flip this search.
    recovery_started = recovery_stopped = now;                          // Start the single recovery deadline and the initial stopped dead time together.
    recovery_state = RECOVERY_STOP;                                     // Wait with motors off before starting or resuming the search.
    previous_control = 0;                                               // Restart correction rate limiting from zero.
    derivative_ready = FALSE;                                           // Suppress derivative kick when beginning or resuming control.
}

// Called instead of normal PD during emergency line search. Respect stopped reversal waits, pivot
// toward the last trusted side, recheck both detectors stopped, and return a fault if the shared
// deadline expires.
static Steering_Result Recover_Line(unsigned long now, unsigned int left,
                                    unsigned int right) {
    unsigned char found = left >= P7_REACQUIRE_LEVEL && right >= P7_REACQUIRE_LEVEL;// Require BOTH calibrated detectors to see tape before accepting reacquisition.
    unsigned char commanded;                                            // TRUE only if the motor layer accepts the requested pivot.

    if (now - recovery_started >= P7_RECOVERY_TIMEOUT_MS) {             // Include stopped waits and repeated rechecks in the same three-second limit.
        Motor_Stop();                                                   // Remove drive through the guarded output layer; the chassis can still coast.
        return STEERING_LINE_LOST;                                      // Tell the route handler to latch ERR LINE and end the run.
    }
    switch (recovery_state) {                                           // Advance only the active recovery step; never block waiting for sensors or time.
        case RECOVERY_STOP:                                             // Motors are off; respect reversal dead time before issuing a pivot.
            if (now - recovery_stopped < P7_DIRECTION_DEAD_MS) break;   // Leave drive off until the configured stopped interval has elapsed.
            if (found) {                                                // Both sensors currently meet the reacquisition threshold.
                recovery_stopped = now;                                 // Start a stopped recheck interval from this event.
                recovery_state = RECOVERY_SETTLE;                       // Keep drive off, then verify tape is still under both detectors.
                break;                                                  // End this state's work for the current call.
            }
            commanded = recovery_direction > 0                          // Select the fixed search side remembered before complete line loss.
                      ? Motor_Clockwise(P7_RECOVERY_DUTY)               // Right wheel reverses and left moves forward only during this emergency pivot.
                      : Motor_Counterclockwise(P7_RECOVERY_DUTY);       // Left reverses and right moves forward for a left emergency pivot.
            if (!commanded) return STEERING_MOTOR_FAULT;                // Do not continue searching after a rejected motor command.
            recovery_state = RECOVERY_TURN;                             // The pivot continues in hardware while new detector pairs are inspected.
            break;                                                      // End this state's work for the current call.

        case RECOVERY_TURN:                                             // Search until both detectors return to tape or the shared deadline expires.
            if (found) {                                                // Both sensors currently meet the reacquisition threshold.
                Motor_Stop();                                           // Remove drive through the guarded output layer; the chassis can still coast.
                recovery_stopped = now;                                 // Start a stopped recheck interval from this event.
                recovery_state = RECOVERY_SETTLE;                       // Keep drive off, then verify tape is still under both detectors.
            }
            break;                                                      // End this state's work for the current call.

        case RECOVERY_SETTLE:                                           // Verify the tape remains present after the chassis has had time to coast.
            if (now - recovery_stopped < P7_DIRECTION_DEAD_MS) break;   // Leave drive off until the configured stopped interval has elapsed.
            if (!found) {                                               // Coasting or sensor movement has invalidated the apparent reacquisition.
                recovery_state = RECOVERY_STOP;                         // Wait with motors off before starting or resuming the search.
                break;                                                  // End this state's work for the current call.
            }
            filtered_left = (int)left;                                  // Seed the filter with the current normalized left reading rather than old or zero history.
            filtered_right = (int)right;                                // Seed the right filter from the same detector-pair snapshot.
            previous_control = 0;                                       // Restart correction rate limiting from zero.
            derivative_ready = FALSE;                                   // Suppress derivative kick when beginning or resuming control.
            recovery_state = RECOVERY_NONE;                             // Return control to normal PD following.
            return Follow_PD(now) ? STEERING_OK : STEERING_MOTOR_FAULT; // Resume PD with fresh filter/derivative history; propagate command failure to the route.

        default:
            break;                                                      // End this state's work for the current call.
    }
    return STEERING_OK;                                                 // No fault; the current command or nonblocking waiting state remains in effect.
}

// Called repeatedly by Follow_Process. Gate control to nominal 10 ms opportunities, require fresh
// ADC pairs, normalize/filter readings, and choose normal PD or emergency recovery. The caller
// stops the route on a returned fault.
Steering_Result Steering_Process(unsigned long now) {
    Sensor_Readings readings;                                           // Local snapshot of the raw left/right detector pair and its publication version.
    unsigned int left;                                                  // Normalized left detector value used by this handler.
    unsigned int right;                                                 // Normalized right detector value used by this handler.
    int direction_error;                                                // Unfiltered calibrated difference used only to remember a recovery side.

    if (now - last_control >= P7_CONTROL_TIMEOUT_MS) return STEERING_LATE; // Report a steering-service gap of 100 ms or more before updating outputs.
    if (now - last_control < P7_CONTROL_MS) return STEERING_OK;         // Return early until the next nominal 10 ms control opportunity.
    last_control = now;                                                 // Record this service opportunity even if no fresh ADC pair is available.
    Sensors_Read(&readings);                                            // Copy a consistent raw pair and version while briefly protecting against ADC ISR updates.
    if (readings.sequence == last_sequence) {                           // The ADC has not published another detector pair.
        if (now - last_adc >= P7_ADC_TIMEOUT_MS) return STEERING_ADC_STALE; // A frozen detector stream is a fault, not permission to steer indefinitely on old readings.
        return STEERING_OK;                                             // No fault; the current command or nonblocking waiting state remains in effect.
    }
    last_sequence = readings.sequence;                                  // Mark this published ADC pair as consumed.
    last_adc = now;                                                     // Restart freshness timing only after observing a new detector pair.
    Sensors_Normalize(&readings, &left, &right);                        // Apply each sensor's own calibration and clamp its result to 0..1000.

    if (recovery_state != RECOVERY_NONE) return Recover_Line(now, left, right); // Recovery temporarily owns steering; normal PD does not fight the pivot.
    if (left < P7_LINE_LOST_LEVEL && right < P7_LINE_LOST_LEVEL) {      // Both below 450 means complete line loss for this tracking geometry.
        Begin_Recovery(now);                                            // Remove drive immediately and initialize the bounded emergency search.
        return STEERING_OK;                                             // No fault; the current command or nonblocking waiting state remains in effect.
    }

    direction_error = (int)right - (int)left - P7_DIFFERENCE_TARGET;    // Calculate a signed difference; casts prevent unsigned subtraction.
    if (left >= P7_LINE_LOST_LEVEL && right >= P7_LINE_LOST_LEVEL) {    // Update remembered direction only while both signals still meet the tape-confidence threshold.
        if (direction_error > P7_ERROR_DEADBAND) last_line_direction = 1; // Remember rightward correction as the last trusted search direction.
        else if (direction_error < -P7_ERROR_DEADBAND) last_line_direction = -1;// Remember leftward correction; near-equal signals retain the previous direction.
    }
    filtered_left += ((int)left - filtered_left) / P7_FILTER_DIVISOR;   // Move left filter halfway toward the new value with divisor 2.
    filtered_right += ((int)right - filtered_right) / P7_FILTER_DIVISOR; // Smooth right identically; stronger filtering reduces noise but adds delay.
    return Follow_PD(now) ? STEERING_OK : STEERING_MOTOR_FAULT;         // Resume PD with fresh filter/derivative history; propagate command failure to the route.
}

int Steering_Error(void) { return previous_error; }                     // Diagnostic getter for the latest deadbanded PD error.
long Steering_Correction(void) { return previous_control; }             // Diagnostic getter for the limited correction actually selected.
// Diagnostic getter used by the display. Returns zero during normal following or the signed
// direction of an active emergency search.
int Steering_Recovery_Direction(void) {
    return recovery_state == RECOVERY_NONE ? 0 : recovery_direction;    // LCD uses zero for normal PD and +/-1 to label an active search.
}
