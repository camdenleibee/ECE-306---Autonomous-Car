// Timed execution of validated requests; phone commands require no SW2 arming step.
#ifndef DRIVE_H
#define DRIVE_H

#define DRIVE_WAIT_POWER (0)
#define DRIVE_IDLE       (1)
#define DRIVE_SETTLING   (2)
#define DRIVE_RUNNING    (3)
#define DRIVE_FAULT      (4)
#define DRIVE_POSTER     (5)
#define DRIVE_ERROR_POWER (1)
#define DRIVE_ERROR_MOTOR (2)

void Drive_Init(void);                // Start with wheels off and wait for the DAC ramp to finish.
void Drive_Process(void);             // Run one bounded executor step from the main loop.
void Drive_Draw_Display(void);         // Compose the calibration or course view at LCD refresh time.
void Drive_Timer_Tick(void);          // Stop an expired movement from the existing 10 ms timer ISR.

extern volatile unsigned char drive_state; // Observe the executor state without reading hardware registers.
extern volatile unsigned char drive_error; // Zero means no power or motor-driver fault was recorded.
extern volatile unsigned char drive_direction; // Last direction selected for execution.
extern volatile unsigned int drive_duration_ms; // Requested duration of the active or last movement.
extern volatile unsigned int drive_completed; // Count movements whose timed execution finished.

#endif
