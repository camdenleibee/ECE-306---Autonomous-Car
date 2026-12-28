#include "Include/macros.h"
#include "Include/project7_config.h"
#include "Include/sensors.h"
#include "Include/motors.h"
#include "Include/steering.h"

typedef enum {
    RECOVERY_NONE, RECOVERY_STOP, RECOVERY_TURN, RECOVERY_SETTLE
} Recovery_State;

static unsigned long last_control;  // Last steering service; controls cadence and detects long gaps.
static unsigned long last_adc;  // Last fresh detector pair; catches a frozen ADC stream.
static unsigned long last_pd;  // Last PD calculation; D accounts for a delayed update.
static unsigned int last_sequence;  // ADC publication number already consumed.

static int filtered_left;  // Smoothed calibrated reading, 0..1000.
static int filtered_right;  // Smoothed calibrated reading, 0..1000.
static int previous_error;  // History for D.
static long previous_control;  // History for correction slew limiting.
static unsigned char derivative_ready;  // Skip D on the first calculation after starting/recovering.

static int last_line_direction;  // Last trusted steering sign, not a measured heading.
static int recovery_direction;  // Hold the same search direction throughout one attempt.
static unsigned long recovery_started;  // One deadline includes pivots and stopped waits.
static unsigned long recovery_stopped;  // Start of reversal/settling wait.
static Recovery_State recovery_state;  // Recovery owns the wheels until the line is confirmed.

// ==================== NORMAL FORWARD PD ====================

// Bound the final wheel command before converting signed arithmetic to unsigned PWM.
static unsigned int Limit_Duty(long duty) {
    if (duty < P7_PWM_MIN) return P7_PWM_MIN;
    if (duty > P7_PWM_MAX) return P7_PWM_MAX;
    return (unsigned int)duty;
}

// Limit steering strength and its rate of change; reduce one forward wheel from its baseline.
static unsigned char Apply_Correction(long control) {
    long right = RIGHT_FORWARD_BASE;  // Restart from baseline each update; reductions do not accumulate.
    long left = LEFT_FORWARD_BASE;

    if (control > P7_MAX_CORRECTION) control = P7_MAX_CORRECTION;
    if (control < -P7_MAX_CORRECTION) control = -P7_MAX_CORRECTION;
    if (control > previous_control + P7_CORRECTION_STEP) control = previous_control + P7_CORRECTION_STEP;  // Limit the change per update, separately from D.
    if (control < previous_control - P7_CORRECTION_STEP) control = previous_control - P7_CORRECTION_STEP;
    previous_control = control;

    if (control > 0) right -= control;  // Positive correction curves right by slowing the right wheel.
    else left += control;  // Negative correction slows the left wheel; normal PD never reverses.
    return Motor_Forward(Limit_Duty(right), Limit_Duty(left));
}

// PD calculation: position error supplies P; the change in error supplies D.
static unsigned char Follow_PD(unsigned long now) {
    int error = filtered_right - filtered_left - P7_DIFFERENCE_TARGET;  // Calibrated right-minus-left balance.
    long derivative = 0;
    long control;

    if (error >= -P7_ERROR_DEADBAND && error <= P7_ERROR_DEADBAND) error = 0;  // Ignore small errors around the target.
    if (derivative_ready && now != last_pd)
        derivative = (long)(error - previous_error) * P7_CONTROL_MS / (long)(now - last_pd);  // Scale error change to one nominal control interval.
    previous_error = error;
    last_pd = now;
    derivative_ready = TRUE;

    control = ((long)P7_KP * error + (long)P7_KD * derivative) / P7_GAIN_DIVISOR;  // P + D, with wide signed arithmetic.
    return Apply_Correction(control);
}

// Normal following only: remember a search side, filter the readings, then calculate PD.
static Steering_Result Follow_Line(unsigned long now, unsigned int left,
                                   unsigned int right) {
    int direction_error;

    direction_error = (int)right - (int)left - P7_DIFFERENCE_TARGET;
    if (left >= P7_LINE_LOST_LEVEL && right >= P7_LINE_LOST_LEVEL) {  // Only trust the search direction while both readings still see tape.
        if (direction_error > P7_ERROR_DEADBAND) last_line_direction = 1;
        else if (direction_error < -P7_ERROR_DEADBAND) last_line_direction = -1;
    }
    filtered_left += ((int)left - filtered_left) / P7_FILTER_DIVISOR;  // Smooth noise before PD; recovery uses unfiltered readings.
    filtered_right += ((int)right - filtered_right) / P7_FILTER_DIVISOR;
    return Follow_PD(now) ? STEERING_OK : STEERING_MOTOR_FAULT;  // Also used to resume forward drive after confirmed recovery.
}

// ==================== LINE-LOSS RECOVERY (NOT PD) ====================

// Complete line loss stops normal PD and starts one timed search toward the last trusted side.
static void Begin_Recovery(unsigned long now) {
    Motor_Stop();
    recovery_direction = last_line_direction;
    recovery_started = recovery_stopped = now;
    recovery_state = RECOVERY_STOP;
    previous_control = 0;
    derivative_ready = FALSE;
}

// Emergency recovery only: stop -> pivot -> stopped recheck -> resume PD, or report failure.
static Steering_Result Recover_Line(unsigned long now, unsigned int left,
                                    unsigned int right) {
    unsigned char found = left >= P7_REACQUIRE_LEVEL && right >= P7_REACQUIRE_LEVEL;  // Both sensors must see tape to accept recovery.
    unsigned char commanded;

    if (now - recovery_started >= P7_RECOVERY_TIMEOUT_MS) {  // Do not restart this deadline after a failed stopped recheck.
        Motor_Stop();
        return STEERING_LINE_LOST;
    }
    switch (recovery_state) {
        case RECOVERY_STOP:  // Respect reversal dead time before starting a pivot.
            if (now - recovery_stopped < P7_DIRECTION_DEAD_MS) break;
            if (found) {
                recovery_stopped = now;
                recovery_state = RECOVERY_SETTLE;
                break;
            }
            commanded = recovery_direction > 0
                      ? Motor_Clockwise(P7_RECOVERY_DUTY)
                      : Motor_Counterclockwise(P7_RECOVERY_DUTY);
            if (!commanded) return STEERING_MOTOR_FAULT;
            recovery_state = RECOVERY_TURN;
            break;

        case RECOVERY_TURN:  // Hardware keeps pivoting between fresh readings.
            if (found) {
                Motor_Stop();
                recovery_stopped = now;
                recovery_state = RECOVERY_SETTLE;
            }
            break;

        case RECOVERY_SETTLE:  // Confirm the tape remains under the stopped car.
            if (now - recovery_stopped < P7_DIRECTION_DEAD_MS) break;
            if (!found) {  // Coasting invalidated the contact; search again in the same direction.
                recovery_state = RECOVERY_STOP;
                break;
            }
            filtered_left = (int)left;
            filtered_right = (int)right;
            previous_control = 0;
            derivative_ready = FALSE;
            recovery_state = RECOVERY_NONE;
            return Follow_PD(now) ? STEERING_OK : STEERING_MOTOR_FAULT;  // Also used to resume forward drive after confirmed recovery.

        default:
            break;
    }
    return STEERING_OK;
}

// ==================== PUBLIC STEERING INTERFACE ====================

// Start following with current sensor values and no old correction or derivative history.
void Steering_Reset(unsigned long now) {
    Sensor_Readings readings;
    unsigned int left;
    unsigned int right;

    Sensors_Read(&readings);
    Sensors_Normalize(&readings, &left, &right);
    filtered_left = (int)left;
    filtered_right = (int)right;
    last_sequence = readings.sequence;
    last_control = last_adc = last_pd = now;  // Timing starts here, not during approach or alignment.

    previous_error = 0;
    previous_control = 0;
    derivative_ready = FALSE;
    recovery_state = RECOVERY_NONE;
    last_line_direction = P7_TRAVEL_CLOCKWISE ? 1 : -1;  // Fallback side until a trustworthy steering error is observed.
    recovery_direction = last_line_direction;
}

// Service at nominal 10 ms intervals, require fresh readings, then choose PD or recovery.
Steering_Result Steering_Process(unsigned long now) {
    Sensor_Readings readings;
    unsigned int left;
    unsigned int right;

    if (now - last_control >= P7_CONTROL_TIMEOUT_MS) return STEERING_LATE;
    if (now - last_control < P7_CONTROL_MS) return STEERING_OK;  // A scheduling gate, not a blocking delay or ADC sample trigger.
    last_control = now;
    Sensors_Read(&readings);
    if (readings.sequence == last_sequence) {  // Do not calculate another correction from the same published pair.
        if (now - last_adc >= P7_ADC_TIMEOUT_MS) return STEERING_ADC_STALE;
        return STEERING_OK;
    }
    last_sequence = readings.sequence;
    last_adc = now;
    Sensors_Normalize(&readings, &left, &right);

    if (recovery_state != RECOVERY_NONE) return Recover_Line(now, left, right);  // Recovery and PD never command the wheels together.
    if (left < P7_LINE_LOST_LEVEL && right < P7_LINE_LOST_LEVEL) {  // Both weak means position is unknown; use recovery instead of PD.
        Begin_Recovery(now);
        return STEERING_OK;
    }

    return Follow_Line(now, left, right);  // The normal forward-only following path.
}

// LCD diagnostic: zero means PD is active; +/-1 identifies the emergency search direction.
int Steering_Recovery_Direction(void) {
    return recovery_state == RECOVERY_NONE ? 0 : recovery_direction;
}
