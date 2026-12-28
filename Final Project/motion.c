#include "msp430.h"
#include "Include/macros.h"
#include "Include/project7_config.h"
#include "Include/project_time.h"
#include "Include/motors.h"
#include "Include/commands.h"       // SW1 and TCP stop both prevent new wheel output.

#define MOTOR_FORWARD (1)
#define MOTOR_REVERSE (2)

static unsigned char right_direction;
static unsigned char left_direction;
static volatile unsigned char active;  // SW1 ISR can stop between foreground calls.
static volatile unsigned long stopped_at;  // Access only with interrupts masked.

// The only low-level stop: disconnect PWM outputs, clear all wheel commands, record real stop time.
static void Stop_Outputs(unsigned long now) {
    TB3CCTL2 = 0;  // Disable right forward; OUT=0 in software-output mode.
    TB3CCTL3 = 0;  // Disable right reverse before selecting right forward.
    TB3CCTL4 = 0;  // Disable left forward; OUT=0 in software-output mode.
    TB3CCTL5 = 0;  // Disable left reverse before selecting left forward.
    RIGHT_FORWARD_SPEED = WHEEL_OFF;
    RIGHT_REVERSE_SPEED = WHEEL_OFF;
    LEFT_FORWARD_SPEED = WHEEL_OFF;
    LEFT_REVERSE_SPEED = WHEEL_OFF;
    if (active) stopped_at = now;  // Repeated stops must not restart the reversal wait.
    active = FALSE;
}

// Safe from the foreground or SW1 ISR; restore the caller's previous interrupt-enable state.
void Motor_Stop(void) {
    unsigned int saved = __get_SR_register();  // Remember GIE so ISR callers do not accidentally enable nesting.
    __disable_interrupt();  // Keep multi-register motor updates atomic.
    Stop_Outputs(project_ms);
    __bis_SR_register(saved & GIE);
}

// Forget earlier direction history and begin with every wheel output off.
void Motor_Init(void) {
    right_direction = 0;
    left_direction = 0;
    active = FALSE;
    stopped_at = 0;
    Motor_Stop();
}

// All drive commands pass here: validate duty/dead time, disable opposite outputs, then apply PWM.
static unsigned char Command_Motors(unsigned char right, unsigned char left,
                                    unsigned int right_duty, unsigned int left_duty) {
    unsigned int saved = __get_SR_register();  // Remember GIE so ISR callers do not accidentally enable nesting.
    unsigned long now;
    unsigned char reversing;

    __disable_interrupt();  // Keep multi-register motor updates atomic.
    now = project_ms;
    if (commands_stop_requested) {
        Stop_Outputs(now);           // A pending emergency stop wins even during a steering update.
        __bis_SR_register(saved & GIE);
        return FALSE;
    }
    if (!right_duty && !left_duty) {  // A zero-drive request is a stop, regardless of requested polarity.
        Stop_Outputs(now);
        __bis_SR_register(saved & GIE);
        return TRUE;
    }

    reversing = (right_direction && right_direction != right) ||
                (left_direction && left_direction != left);
    if (right_duty >= WHEEL_PERIOD || left_duty >= WHEEL_PERIOD ||
        (reversing && (active || now - stopped_at < P7_DIRECTION_DEAD_MS))) {  // Never change polarity while active or before stopped dead time.
        Stop_Outputs(now);
        __bis_SR_register(saved & GIE);
        return FALSE;
    }

    if (right == MOTOR_FORWARD) {
        TB3CCTL3 = 0;  // Disable right reverse before selecting right forward.
        RIGHT_REVERSE_SPEED = WHEEL_OFF;
        RIGHT_FORWARD_SPEED = right_duty;
        TB3CCTL2 = right_duty ? (TB3CCTL2 & OUT) | OUTMOD_7 : 0;  // Retain the existing PWM output state while updating duty.
    } else {
        TB3CCTL2 = 0;  // Disable right forward; OUT=0 in software-output mode.
        RIGHT_FORWARD_SPEED = WHEEL_OFF;
        RIGHT_REVERSE_SPEED = right_duty;
        TB3CCTL3 = right_duty ? (TB3CCTL3 & OUT) | OUTMOD_7 : 0;  // Opposite output is already disabled.
    }

    if (left == MOTOR_FORWARD) {
        TB3CCTL5 = 0;  // Disable left reverse before selecting left forward.
        LEFT_REVERSE_SPEED = WHEEL_OFF;
        LEFT_FORWARD_SPEED = left_duty;
        TB3CCTL4 = left_duty ? (TB3CCTL4 & OUT) | OUTMOD_7 : 0;  // Retain the existing PWM output state while updating duty.
    } else {
        TB3CCTL4 = 0;  // Disable left forward; OUT=0 in software-output mode.
        LEFT_FORWARD_SPEED = WHEEL_OFF;
        LEFT_REVERSE_SPEED = left_duty;
        TB3CCTL5 = left_duty ? (TB3CCTL5 & OUT) | OUTMOD_7 : 0;  // Opposite output is already disabled.
    }

    right_direction = right;
    left_direction = left;
    active = right_duty || left_duty;
    __bis_SR_register(saved & GIE);
    return TRUE;
}

// Normal PD changes these two forward duties; it cannot request a reverse direction.
unsigned char Motor_Forward(unsigned int right_duty, unsigned int left_duty) {
    return Command_Motors(MOTOR_FORWARD, MOTOR_FORWARD, right_duty, left_duty);
}

// Drive both wheels in reverse using the same validated, interlocked motor update.
unsigned char Motor_Backward(unsigned int right_duty, unsigned int left_duty) {
    return Command_Motors(MOTOR_REVERSE, MOTOR_REVERSE, right_duty, left_duty);
}

// Pivot clockwise: right reverse, left forward.
unsigned char Motor_Clockwise(unsigned int duty) {
    return Command_Motors(MOTOR_REVERSE, MOTOR_FORWARD, duty, duty);
}

// Pivot counterclockwise: right forward, left reverse.
unsigned char Motor_Counterclockwise(unsigned int duty) {
    return Command_Motors(MOTOR_FORWARD, MOTOR_REVERSE, duty, duty);
}
