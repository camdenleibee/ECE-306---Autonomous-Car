#ifndef MOTORS_H
#define MOTORS_H

void Motor_Init(void);                          // Initialize direction history and stop outputs.
void Motor_Stop(void);                          // Safe from foreground or the SW1 ISR.
unsigned char Motor_Forward(unsigned int right_duty, unsigned int left_duty);
unsigned char Motor_Backward(unsigned int right_duty, unsigned int left_duty); // Reuse the same polarity and dead-time interlocks.
unsigned char Motor_Clockwise(unsigned int duty);
unsigned char Motor_Counterclockwise(unsigned int duty);

#endif
