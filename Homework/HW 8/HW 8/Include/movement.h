#ifndef MOVEMENT_H
#define MOVEMENT_H

typedef enum {
    P7_CALIBRATING, P7_READY, P7_START_WAIT, P7_APPROACH, P7_APPROACH_ADVANCE,
    P7_INTERCEPT_WAIT, P7_ALIGN, P7_ALIGN_ADJUST, P7_FOLLOW_WAIT, P7_FOLLOW,
    P7_EXIT_WAIT, P7_EXIT_TURN, P7_CENTER_WAIT, P7_CENTER_DRIVE,
    P7_DONE, P7_ERROR
} Movement_State;

typedef enum {
    P7_FAULT_NONE, P7_FAULT_ADC, P7_FAULT_DAC, P7_FAULT_APPROACH,
    P7_FAULT_ALIGN, P7_FAULT_LINE, P7_FAULT_CONTROL, P7_FAULT_MOTOR
} Movement_Fault;

void Movement_Init(void);                      // Start sensor calibration with motors off.
void Movement_Process(unsigned char start, unsigned char action); // Service buttons and the current route step.
Movement_State Movement_Status(void);          // Current route state for the LCD.
Movement_Fault Movement_Error(void);           // Last stop reason for the LCD.
unsigned long Movement_Elapsed(void);           // Live or frozen elapsed run time.
unsigned char Movement_Lap_Number(void);        // Timed lap label, not measured revolutions.

#endif
