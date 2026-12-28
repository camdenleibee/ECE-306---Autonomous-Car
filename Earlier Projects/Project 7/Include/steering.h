#ifndef STEERING_H
#define STEERING_H

typedef enum {
    STEERING_OK, STEERING_ADC_STALE, STEERING_LINE_LOST,                // Normal/waiting, frozen detector data, or failed emergency search.
    STEERING_LATE, STEERING_MOTOR_FAULT                                 // Late foreground control or rejected motor command.
} Steering_Result;

void Steering_Reset(unsigned long now);                                 // Called once when confirmed alignment enters following. Seed filters from a consistent sensor snapshot, clear old PD history, and reset the emergency-search state.
Steering_Result Steering_Process(unsigned long now);                    // Called repeatedly by Follow_Process. Gate control to nominal 10 ms opportunities, require fresh ADC pairs, normalize/filter readings, and choose normal PD or emergency recovery. The caller stops the route on a returned fault.
int Steering_Error(void);
long Steering_Correction(void);
int Steering_Recovery_Direction(void);                                  // Diagnostic getter used by the display. Returns zero during normal following or the signed direction of an active emergency search.

#endif
