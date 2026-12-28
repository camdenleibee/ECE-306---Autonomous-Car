#ifndef MOVEMENT_H
#define MOVEMENT_H

typedef enum {
    P7_CALIBRATING, P7_READY, P7_START_WAIT, P7_APPROACH, P7_APPROACH_ADVANCE,               // Sensor setup, idle-ready, startup wait, and first tape approach.
    P7_INTERCEPT_WAIT, P7_ALIGN, P7_ALIGN_ADJUST, P7_FOLLOW_WAIT, P7_FOLLOW,             // Contact pause, sensor-guided pivot, stopped confirmation, and PD following.
    P7_EXIT_WAIT, P7_EXIT_TURN, P7_CENTER_WAIT, P7_CENTER_DRIVE,        // Stopped exit pause, timed inward pivot, stopped forward pause, and timed center drive.
    P7_DONE, P7_ERROR                                                   // Terminal stopped states: ordinary completion/user stop or latched fault.
} Movement_State;

typedef enum {
    P7_FAULT_NONE, P7_FAULT_ADC, P7_FAULT_DAC, P7_FAULT_APPROACH,       // No error, stale ADC, incomplete DAC startup, or approach timeout.
    P7_FAULT_ALIGN, P7_FAULT_LINE, P7_FAULT_CONTROL,                    // Alignment failure, failed emergency recovery, or invalid/late foreground control.
    P7_FAULT_MOTOR, P7_FAULT_TIMING                                     // Motor interlock/watchdog error or retained timing-fault compatibility value.
} Movement_Fault;

extern volatile unsigned char seq_active;                               // Whether the route is active; also makes another SW1 press act as stop.
extern volatile unsigned char motion_state;                             // Retained legacy compatibility variable; the P7 route uses movement_state instead.

void Movement_Init(void);                                               // Called once from main after hardware setup. Leave motors off and start the existing SW2 calibration workflow before any route can begin.
void Movement_Process(unsigned char start, unsigned char action);       // Main-loop entry point. SW1 starts/stops, SW2 calibrates only while stopped, active faults override the route, and successful foreground service renews the motor watchdog.
Movement_State Movement_Status(void);
Movement_Fault Movement_Error(void);
unsigned long Movement_Elapsed(void);                                   // Display helper. Return live total elapsed time during a run or the frozen duration afterward; cap only the LCD representation.
unsigned char Movement_Lap_Number(void);                                // Display helper. Divide following into the first and second fixed time intervals; it does not detect completed physical revolutions.
void Start_Sequence(void);
void Sequence_Process(void);
void Motion_Display(void);                                              // Called from main when a display refresh is due. Combine route/calibration status, elapsed time, and raw detector rows.
void PWM_Test_Process(unsigned char start);
#endif
