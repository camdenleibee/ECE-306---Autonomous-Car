#ifndef MOTORS_H
#define MOTORS_H

void Motor_Init(void);                                                  // Called once after Timer B3 initialization. Reset motor state and guarantee outputs are stopped before movement can begin.
void Motor_Stop(void);                                                  // Atomic public stop. Safe from foreground or an ISR because it restores only the caller's previous interrupt-enable state.
void Motor_Keepalive(void);                                             // Called after successful active foreground route service. Renewal prevents the independent B1 motor watchdog from expiring.
void Motor_Timer_Tick(void);                                            // Called by the B1 ISR every control-clock tick. If foreground stops renewing the lease, force drive off and latch a motor fault.
unsigned char Motor_Fault(void);
void Motor_Clear_Fault(void);
unsigned char Motor_Forward(unsigned int right_duty, unsigned int left_duty); // Called by PD and forward route legs. Both wheels remain forward; different duties create steering without reversing.
unsigned char Motor_Reverse(unsigned int right_duty, unsigned int left_duty); // Legacy full reverse command retained for older files; not used by normal PD circle following.
unsigned char Motor_Clockwise(unsigned int duty);                       // Equal-duty clockwise pivot used for alignment, emergency search, and the fixed inward turn.
unsigned char Motor_Counterclockwise(unsigned int duty);                // Equal-duty counterclockwise pivot for the mirrored route or a left emergency search.
unsigned char Motor_Clockwise_Adjust(unsigned int reverse_duty, unsigned int forward_duty);// Legacy unequal-duty clockwise pivot retained for compatibility; there is no selectable bounce-follow controller.
unsigned char Motor_Counterclockwise_Adjust(unsigned int reverse_duty, unsigned int forward_duty);// Legacy unequal-duty counterclockwise pivot retained for compatibility.

#endif
