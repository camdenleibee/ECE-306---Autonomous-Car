#ifndef PROJECT_TIME_H
#define PROJECT_TIME_H

// 32-bit software clock advanced by 10 in B1 ISR; this is not the hardware PWM counter.
extern volatile unsigned long project_ms;
// Take an atomic 32-bit millisecond snapshot on a 16-bit MCU; volatile alone is not sufficient.
unsigned long Time_Now(void);

#endif
