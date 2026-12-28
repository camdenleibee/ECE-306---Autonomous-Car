#ifndef SENSORS_H
#define SENSORS_H

typedef struct {
    unsigned int left;                                                  // Raw left ADC reading copied into a consistent detector-pair snapshot.
    unsigned int right;                                                 // Raw right ADC reading copied into a consistent detector-pair snapshot.
    unsigned int sequence;                                              // Version number identifying the published raw detector pair.
} Sensor_Readings;

typedef struct {
    unsigned int left_ambient;                                          // Averaged emitter-off left reading used to validate emitter response.
    unsigned int right_ambient;                                         // Averaged emitter-off right reading.
    unsigned int left_white;                                            // Averaged raw white endpoint for left normalization.
    unsigned int right_white;                                           // Averaged raw white endpoint for right normalization.
    unsigned int left_black;                                            // Averaged raw black endpoint for left normalization.
    unsigned int right_black;                                           // Averaged raw black endpoint for right normalization.
} Sensor_Calibration;

typedef enum {
    CAL_AMBIENT_WAIT, CAL_AMBIENT_CAPTURE, CAL_LIGHT_SETTLE,            // Wait/capture ambient, then settle after enabling the emitter.
    CAL_WHITE_WAIT, CAL_WHITE_CAPTURE, CAL_BLACK_WAIT,                  // Prompt/capture white, then prompt for black.
    CAL_BLACK_CAPTURE, CAL_READY, CAL_ERROR                             // Capture black, then accept valid calibration or report failure.
} Calibration_State;

extern Sensor_Calibration sensor_calibration;                           // Stored ambient, emitter-on white, and emitter-on black levels for both detectors.

void Sensors_Set_Sampling(unsigned char enabled);                     // Power ADC sampling on only for calibration and the poster.
void Sensors_Timer_Tick(void);                                         // Start one matched pair on the 10 ms timer.
void Sensors_Read(Sensor_Readings *readings);                           // Called by route, steering, calibration, and display. Briefly mask interrupts to copy a consistent raw detector pair and its publication version; restore the caller's previous interrupt state.
void Sensors_Normalize(const Sensor_Readings *raw, unsigned int *left, unsigned int *right);// Called after a raw pair snapshot. Independently normalize left and right so their unequal raw ADC offsets/spans can be compared by PD.
void Calibration_Start(unsigned long now);                              // Called at boot or by SW2 while stopped. Turn the emitter off and wait for the ambient capture; calibration is retained, route-duration teaching is not.
void Calibration_Process(unsigned long now, unsigned char action);      // Called by Movement_Process while calibrating. Interpret SW2 as ambient/white/black capture commands and advance timed sampling/settling steps.
Calibration_State Calibration_Status(void);
unsigned char Calibration_Ready(void);

#endif
