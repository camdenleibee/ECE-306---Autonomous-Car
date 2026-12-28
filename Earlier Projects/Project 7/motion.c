#include "msp430.h"
#include "Include/macros.h"
#include "Include/ports.h"
#include "Include/project7_config.h"
#include "Include/project_time.h"
#include "Include/motors.h"

#define MOTOR_FORWARD (1)
#define MOTOR_REVERSE (2)

static unsigned char right_direction;                                   // Last right-wheel polarity, retained through stops to enforce reversal dead time.
static unsigned char left_direction;                                    // Last left-wheel polarity, retained through stops for the same check.
static volatile unsigned char active;                                   // Shared with B1 ISR; TRUE while nonzero motor commands are active.
static volatile unsigned char motor_fault;                              // Latched fault rejects new drive until cleared while stopped.
static volatile unsigned int motor_lease;                               // Independent B1 countdown; foreground service must renew it.
static volatile unsigned long stopped_at;                               // Time drive last became inactive; protected because 32-bit access is not atomic.

// Private low-level stop used by foreground and the motor watchdog ISR. Force all four direction
// outputs low, clear duties, and preserve the first actual stopped timestamp.
static void Stop_Outputs(unsigned long now) {
    TB3CCTL2 = 0;                                                       // Force right-forward output low using output mode 0 with OUT cleared.
    TB3CCTL3 = 0;                                                       // Force right-reverse output low before permitting forward drive.
    TB3CCTL4 = 0;                                                       // Force left-forward output low.
    TB3CCTL5 = 0;                                                       // Force left-reverse output low before permitting forward drive.
    RIGHT_FORWARD_SPEED = WHEEL_OFF;                                    // Clear the right-forward compare command.
    RIGHT_REVERSE_SPEED = WHEEL_OFF;                                    // Clear the opposite right-reverse compare command.
    LEFT_FORWARD_SPEED = WHEEL_OFF;                                     // Clear the left-forward compare command.
    LEFT_REVERSE_SPEED = WHEEL_OFF;                                     // Clear the opposite left-reverse compare command.
    if (active) stopped_at = now;                                       // Record the first actual stop; repeated stops must not restart the dead-time clock.
    active = FALSE;                                                     // Tell foreground and ISR that drive is inactive.
    motor_lease = 0;                                                    // No live command remains to renew.
}

// Atomic public stop. Safe from foreground or an ISR because it restores only the caller's previous
// interrupt-enable state.
void Motor_Stop(void) {
    unsigned int saved = __get_SR_register();                           // Save the caller's interrupt-enable state before a critical section.

    __disable_interrupt();                                              // Keep the ISR from changing shared motor state or registers mid-operation.
    Stop_Outputs(project_ms);                                           // Remove all drive using the current B1 millisecond clock.
    __bis_SR_register(saved & GIE);                                     // Restore the previous interrupt state instead of blindly enabling interrupts.
}

// Called once after Timer B3 initialization. Reset motor state and guarantee outputs are stopped
// before movement can begin.
void Motor_Init(void) {
    right_direction = 0;                                                // No right-wheel polarity has been commanded since initialization.
    left_direction = 0;                                                 // No left-wheel polarity has been commanded since initialization.
    active = FALSE;                                                     // Tell foreground and ISR that drive is inactive.
    motor_fault = FALSE;                                                // Clear the latched software motor fault.
    stopped_at = 0;                                                     // Initialize the shared stopped-time reference.
    Motor_Stop();                                                       // Remove drive through the guarded output layer; the chassis can still coast.
}

// Private polarity interlock. A changed motor direction is permitted only while inactive and after
// the configured stopped dead time.
static unsigned char Directions_Conflict(unsigned char right, unsigned char left,
                                        unsigned long now) {
    unsigned char reversing;                                            // TRUE if either requested polarity differs from its last nonzero polarity.

    reversing = ((right_direction && right_direction != right) ||       // Compare the right request with the last right direction.
                 (left_direction && left_direction != left));           // Also detect an attempted left-wheel direction change.
    return reversing && (active || now - stopped_at < P7_DIRECTION_DEAD_MS); // Reject reversal while active or before the required stopped interval has elapsed.
}

// Single hardware-writing path for movement and PD. Validate commands/interlocks, disable each
// opposite direction before enabling the selected PWM, then renew the motor lease.
static unsigned char Command_Motors(unsigned char right, unsigned char left,
                                    unsigned int right_duty, unsigned int left_duty) {
    unsigned int saved = __get_SR_register();                           // Save the caller's interrupt-enable state before a critical section.
    unsigned long now;                                                  // Local consistent timestamp captured inside the motor critical section.

    __disable_interrupt();                                              // Keep the ISR from changing shared motor state or registers mid-operation.
    now = project_ms;                                                   // Read the shared 32-bit clock while interrupts are masked.
    if (!right_duty && !left_duty) {                                    // A request with both duties zero is a stop, not a direction change.
        Stop_Outputs(now);                                              // Force all four motor outputs low before returning or latching a fault.
        __bis_SR_register(saved & GIE);                                 // Restore the previous interrupt state instead of blindly enabling interrupts.
        return TRUE;                                                    // Report a successfully accepted result or command.
    }
    if (motor_fault || right_duty >= WHEEL_PERIOD || left_duty >= WHEEL_PERIOD ||// Reject a latched fault or duty outside the permitted hardware period.
        Directions_Conflict(right, left, now) ||                        // Reject unsafe forward/reverse transitions.
        (RIGHT_FORWARD_SPEED && RIGHT_REVERSE_SPEED) ||                 // Detect conflicting right motor commands.
        (LEFT_FORWARD_SPEED && LEFT_REVERSE_SPEED)) {                   // Detect conflicting left motor commands.
        Stop_Outputs(now);                                              // Force all four motor outputs low before returning or latching a fault.
        motor_fault = TRUE;                                             // Latch the motor fault so later requests cannot silently restart drive.
        P1OUT |= RED_LED;                                               // Make the output fault visible.
        __bis_SR_register(saved & GIE);                                 // Restore the previous interrupt state instead of blindly enabling interrupts.
        return FALSE;                                                   // Report that no usable result or accepted command is available to the caller.
    }

    if (right == MOTOR_FORWARD) {                                       // Select ONLY the right-forward PWM channel.
        TB3CCTL3 = 0;                                                   // Force right-reverse output low before permitting forward drive.
        RIGHT_REVERSE_SPEED = WHEEL_OFF;                                // Clear the opposite right-reverse compare command.
        RIGHT_FORWARD_SPEED = right_duty;                               // Write the requested right-forward pulse width.
        TB3CCTL2 = right_duty ? (TB3CCTL2 & OUT) | OUTMOD_7 : 0;        // Enable reset/set PWM for nonzero right-forward duty; preserve the current OUT latch on updates.
    } else {
        TB3CCTL2 = 0;                                                   // Force right-forward output low using output mode 0 with OUT cleared.
        RIGHT_FORWARD_SPEED = WHEEL_OFF;                                // Clear the right-forward compare command.
        RIGHT_REVERSE_SPEED = right_duty;                               // Write right-reverse duty only after disabling right-forward output.
        TB3CCTL3 = right_duty ? (TB3CCTL3 & OUT) | OUTMOD_7 : 0;        // Enable only the selected right-reverse channel, or force it low for zero duty.
    }
    if (left == MOTOR_FORWARD) {                                        // Select ONLY the left-forward PWM channel.
        TB3CCTL5 = 0;                                                   // Force left-reverse output low before permitting forward drive.
        LEFT_REVERSE_SPEED = WHEEL_OFF;                                 // Clear the opposite left-reverse compare command.
        LEFT_FORWARD_SPEED = left_duty;                                 // Write the requested left-forward pulse width.
        TB3CCTL4 = left_duty ? (TB3CCTL4 & OUT) | OUTMOD_7 : 0;         // Enable reset/set PWM for nonzero left-forward duty.
    } else {
        TB3CCTL4 = 0;                                                   // Force left-forward output low.
        LEFT_FORWARD_SPEED = WHEEL_OFF;                                 // Clear the left-forward compare command.
        LEFT_REVERSE_SPEED = left_duty;                                 // Write left-reverse duty only after disabling left-forward output.
        TB3CCTL5 = left_duty ? (TB3CCTL5 & OUT) | OUTMOD_7 : 0;         // Enable only the selected left-reverse channel, or force it low for zero duty.
    }
    right_direction = right;                                            // Remember the accepted right polarity for the next reversal check.
    left_direction = left;                                              // Remember the accepted left polarity.
    active = (right_duty || left_duty);                                 // The motor command is active if either duty is nonzero.
    motor_lease = active ? P7_MOTOR_LEASE_TICKS : 0;                    // Start/renew the watchdog for the accepted active command.
    __bis_SR_register(saved & GIE);                                     // Restore the previous interrupt state instead of blindly enabling interrupts.
    return TRUE;                                                        // Report a successfully accepted result or command.
}

// Called by PD and forward route legs. Both wheels remain forward; different duties create steering
// without reversing.
unsigned char Motor_Forward(unsigned int right_duty, unsigned int left_duty) {
    return Command_Motors(MOTOR_FORWARD, MOTOR_FORWARD, right_duty, left_duty); // Normal PD route: request both wheels forward through one guarded output path.
}

// Legacy full reverse command retained for older files; not used by normal PD circle following.
unsigned char Motor_Reverse(unsigned int right_duty, unsigned int left_duty) {
    return Command_Motors(MOTOR_REVERSE, MOTOR_REVERSE, right_duty, left_duty); // Legacy whole-car reverse request; normal PD following does not call this.
}

// Equal-duty clockwise pivot used for alignment, emergency search, and the fixed inward turn.
unsigned char Motor_Clockwise(unsigned int duty) {
    return Command_Motors(MOTOR_REVERSE, MOTOR_FORWARD, duty, duty);    // Clockwise pivot uses right reverse and left forward.
}

// Equal-duty counterclockwise pivot for the mirrored route or a left emergency search.
unsigned char Motor_Counterclockwise(unsigned int duty) {
    return Command_Motors(MOTOR_FORWARD, MOTOR_REVERSE, duty, duty);    // Counterclockwise pivot uses right forward and left reverse.
}

// Legacy unequal-duty clockwise pivot retained for compatibility; there is no selectable
// bounce-follow controller.
unsigned char Motor_Clockwise_Adjust(unsigned int reverse_duty, unsigned int forward_duty) {
    return Command_Motors(MOTOR_REVERSE, MOTOR_FORWARD, reverse_duty, forward_duty);// Legacy unequal-duty clockwise pivot; not selected as a normal following controller.
}

// Legacy unequal-duty counterclockwise pivot retained for compatibility.
unsigned char Motor_Counterclockwise_Adjust(unsigned int reverse_duty, unsigned int forward_duty) {
    return Command_Motors(MOTOR_FORWARD, MOTOR_REVERSE, forward_duty, reverse_duty);// Legacy unequal-duty counterclockwise pivot.
}

// Called after successful active foreground route service. Renewal prevents the independent B1
// motor watchdog from expiring.
void Motor_Keepalive(void) {
    if (active && !motor_fault) motor_lease = P7_MOTOR_LEASE_TICKS;     // Foreground renews the lease only for an active, fault-free command.
}

// Called by the B1 ISR every control-clock tick. If foreground stops renewing the lease, force
// drive off and latch a motor fault.
void Motor_Timer_Tick(void) {
    if (!active) return;                                                // No watchdog countdown is needed while all drive is off.
    if (motor_lease) motor_lease--;                                     // One B1 interrupt consumes one lease tick.
    if (!motor_lease) {                                                 // Missing foreground renewal has exhausted the allowed command lifetime.
        Stop_Outputs(project_ms);                                       // Remove all drive using the current B1 millisecond clock.
        motor_fault = TRUE;                                             // Latch the motor fault so later requests cannot silently restart drive.
        P1OUT |= RED_LED;                                               // Make the output fault visible.
    }
}

unsigned char Motor_Fault(void) { return motor_fault; }                 // Read the latched output/watchdog fault.
void Motor_Clear_Fault(void) { if (!active) motor_fault = FALSE; }      // Clear a fault only while drive is inactive.

void All_Mot_OFF(void) { Motor_Stop(); }                                // Legacy name delegates to the same guarded stop.
void Forward(void) { Motor_Forward(RIGHT_FORWARD_BASE, LEFT_FORWARD_BASE); } // Legacy forward wrapper using the established wheel baselines.
void Reverse(void) { Motor_Reverse(RIGHT_REVERSE_BASE, LEFT_REVERSE_BASE); } // Legacy whole-car reverse wrapper; not normal PD.
void Spin_ClockWise(void) { Motor_Clockwise(SLOW); }                    // Legacy pivot wrapper; the new route uses its own configured duties.
void Spin_Counter_ClockWise(void) { Motor_Counterclockwise(SLOW); }     // Legacy counterclockwise wrapper retained for older source compatibility.
unsigned char Forward_Adjust(unsigned int right, unsigned int left) { return Motor_Forward(right, left); }// Legacy adjustable-forward wrapper routed through the motor interlocks.
// Legacy extra command consistency check. Reject simultaneous nonzero forward/reverse compare
// commands on either wheel.
void check_simul_dir(void) {
    if ((RIGHT_FORWARD_SPEED && RIGHT_REVERSE_SPEED) || (LEFT_FORWARD_SPEED && LEFT_REVERSE_SPEED)) {// Legacy consistency check: stop if either wheel has both direction commands nonzero.
        Motor_Stop();                                                   // Remove drive through the guarded output layer; the chassis can still coast.
        motor_fault = TRUE;                                             // Latch the motor fault so later requests cannot silently restart drive.
        P1OUT |= RED_LED;                                               // Make the output fault visible.
    }
}
