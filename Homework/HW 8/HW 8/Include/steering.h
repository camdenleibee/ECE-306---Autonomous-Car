#ifndef STEERING_H
#define STEERING_H

typedef enum {
    STEERING_OK, STEERING_ADC_STALE, STEERING_LINE_LOST,
    STEERING_LATE, STEERING_MOTOR_FAULT
} Steering_Result;

void Steering_Reset(unsigned long now);             // Seed PD history after confirmed alignment.
Steering_Result Steering_Process(unsigned long now); // Service either forward PD or emergency recovery.
int Steering_Recovery_Direction(void);               // LCD: 0=PD, +1=right search, -1=left search.

#endif
