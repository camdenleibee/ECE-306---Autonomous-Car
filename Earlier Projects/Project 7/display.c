#include "msp430.h"
#include <string.h>
#include "Include/macros.h"
#include "Include/ports.h"
#include "Include/functions.h"
#include "Include/project7_config.h"
#include "Include/sensors.h"
#include "Include/movement.h"
#include "Include/steering.h"

extern char display_line[4][11];                                        // Four ten-character LCD rows plus their terminating null bytes.
extern volatile unsigned char update_display;                           // B0 ISR request for a 200 ms foreground display refresh.
extern volatile unsigned char display_changed;                          // LCD text buffer has changed; foreground should transmit it at the scheduled update.
extern volatile unsigned int ADC_Thumb;                                 // Latest raw thumbwheel measurement, independent of the PD detectors.
extern volatile unsigned char thousands;                                // Shared legacy decimal thousands digit.
extern volatile unsigned char hundreds;                                 // Shared legacy decimal hundreds digit.
extern volatile unsigned char tens;                                     // Shared legacy decimal tens digit.
extern volatile unsigned char ones;                                     // Shared legacy decimal ones digit.

// Called by main. Consume the slower display-refresh flag and send changed text in foreground; this
// does not schedule steering.
void Display_Process(void) {
    if (!update_display) return;                                        // Wait for B0's display request; LCD timing does not determine the PD update rate.
    update_display = FALSE;                                             // Consume this refresh request once.
    if (display_changed) {                                              // Transmit only when the prepared LCD text has changed.
        display_changed = FALSE;                                        // Mark the prepared rows as handled before the transfer.
        Display_Update(0, 0, 0, 0);                                     // Send buffered rows from foreground, never inside the sensor/timing ISR.
    }
}

// Legacy digit helper. Split a value into decimal digits used by older display code.
void HEXtoBCD(int value) {
    thousands = value / 1000;                                           // Extract the thousands digit for legacy formatting.
    hundreds = value / 100 % 10;                                        // Extract the hundreds digit.
    tens = value / 10 % 10;                                             // Extract the tens digit.
    ones = value % 10;                                                  // Extract the ones digit.
}

// Private LCD formatter. Copy a ten-character template and replace the four raw-value digits
// without floating-point formatting.
static void Sensor_Number(unsigned char row, const char *label, unsigned int value) {
    strcpy(display_line[row], label);                                   // Start with the caller's fixed-width row template.
    display_line[row][4] = value / 1000 % 10 + '0';                     // Place the thousands digit in the raw sensor field.
    display_line[row][5] = value / 100 % 10 + '0';                      // Place the hundreds digit.
    display_line[row][6] = value / 10 % 10 + '0';                       // Place the tens digit.
    display_line[row][7] = value % 10 + '0';                            // Place the ones digit; label templates preserve the row terminator.
}

// Prepare actual emitter state and raw thumb/left/right values. Raw readings are not the normalized
// values used for PD.
void Sensor_Display(void) {
    Sensor_Readings readings;                                           // Local snapshot of the raw left/right detector pair and its publication version.

    Sensors_Read(&readings);                                            // Copy a consistent raw pair and version while briefly protecting against ADC ISR updates.
    strcpy(display_line[0], (P2OUT & IR_LED) ? "IR: ON    " : "IR: OFF   "); // Show actual emitter output state in the sensor-only view.
    Sensor_Number(1, "THB:0000  ", ADC_Thumb);                          // Format the raw thumbwheel reading before the route view replaces this row with elapsed time.
    Sensor_Number(2, "LFT:0000  ", readings.left);                      // Display RAW left ADC counts, not the normalized PD input.
    Sensor_Number(3, "RGT:0000  ", readings.right);                     // Display RAW right ADC counts.
    display_changed = TRUE;                                             // Ask Display_Process to transfer the prepared rows at its scheduled refresh.
}

// Private display-only mapping from calibration state to SW2 prompts.
static const char *Calibration_Title(void) {
    switch (Calibration_Status()) {                                     // Translate calibration states to prompts without changing calibration behavior.
        case CAL_AMBIENT_WAIT: return "AMB: SW2  ";                     // SW2 begins ambient capture only after the emitter-off settling interval.
        case CAL_WHITE_WAIT: return "WHITE: SW2";                       // Show WHITE: SW2 for this state; display text never commands motors.
        case CAL_BLACK_WAIT: return "BLACK: SW2";                       // Wait for BOTH detectors on black before accepting the black capture.
        case CAL_ERROR: return "CAL ERR S2";                            // Show CAL ERR S2 for this state; display text never commands motors.
        case CAL_LIGHT_SETTLE: return "IR SETTLE ";                     // Allow emitter illumination to stabilize before showing the white prompt.
        default: return "SAMPLING  ";                                   // Fallback display label for other states.
    }
}

// Private display-only mapping from the latched movement fault to its LCD error label.
static const char *Fault_Title(void) {
    switch (Movement_Error()) {                                         // Translate the latched route fault to a short label.
        case P7_FAULT_ADC: return "ERR ADC   ";                         // Show ERR ADC for this state; display text never commands motors.
        case P7_FAULT_DAC: return "ERR DAC   ";                         // Show ERR DAC for this state; display text never commands motors.
        case P7_FAULT_APPROACH: return "ERR FIND  ";                    // Show ERR FIND for this state; display text never commands motors.
        case P7_FAULT_ALIGN: return "ERR ALIGN ";                       // Show ERR ALIGN for this state; display text never commands motors.
        case P7_FAULT_LINE: return "ERR LINE  ";                        // Show ERR LINE for this state; display text never commands motors.
        case P7_FAULT_MOTOR: return "ERR MOTOR ";                       // Show ERR MOTOR for this state; display text never commands motors.
        case P7_FAULT_TIMING: return "ERR TIMING";                      // Show ERR TIMING for this state; display text never commands motors.
        default: return "ERR CTRL  ";                                   // Fallback display label for other states.
    }
}

// Private display-only mapping for route steps and emergency search status.
static const char *Movement_Title(void) {
    switch (Movement_Status()) {                                        // Translate current route/recovery state to LCD status.
        case P7_CALIBRATING: return Calibration_Title();                // Show the current SW2 calibration prompt.
        case P7_READY: return "READY SW1 ";                             // Show READY SW1 for this state; display text never commands motors.
        case P7_START_WAIT: return "WAITING   ";                        // Startup: wait without blocking until both time and DAC-ready conditions hold.
        case P7_APPROACH: return "INTERCEPT ";                          // Show INTERCEPT for this state; display text never commands motors.
        case P7_APPROACH_ADVANCE: return "OVER TAPE ";                    // Forward overrun is in progress; the stopped pause/alignment comes next.
        case P7_INTERCEPT_WAIT: return "BLACK LINE";                    // Tape reached: motors remain off during the pre-alignment pause.
        case P7_ALIGN: return "TURN ALIGN";                             // Show TURN ALIGN for this state; display text never commands motors.
        case P7_ALIGN_ADJUST: return "ADJUSTING ";                        // Short sensor-directed alignment pulse, not normal PD or emergency search.
        case P7_FOLLOW_WAIT: return "CHECK LINE";                       // Alignment finished: allow coasting to settle before initializing following history.
        case P7_FOLLOW:
            if (Steering_Recovery_Direction() < 0) return "RECOVER L "; // A left label means emergency search, not ordinary PD correction.
            if (Steering_Recovery_Direction() > 0) return "RECOVER R "; // A right label likewise identifies emergency recovery.
            return Movement_Lap_Number() == 1 ? "CIRCLE 1/2" : "CIRCLE 2/2"; // Display a time-estimated lap interval, not a measured revolution.
        case P7_EXIT_WAIT: return "EXIT WAIT ";                         // End of timed following: remain stopped before selecting the exit pivot.
        case P7_EXIT_TURN:                                              // Final pivot: stop on elapsed turn duration, not on a measured heading.
            return P7_TRAVEL_CLOCKWISE ? "TURN CW   " : "TURN CCW  ";   // Show configured inward pivot direction; recovery votes are no longer used.
        case P7_CENTER_WAIT: return "CENTERWAIT";                       // Keep wheels off before reversing the pivot wheel back to forward.
        case P7_CENTER_DRIVE: return "TO CENTER ";                      // Timed forward travel toward the presumed center; no position sensor is used.
        case P7_DONE: return "STOPPED   ";                              // Show STOPPED for this state; display text never commands motors.
        case P7_ERROR: return Fault_Title();                            // Show the latched route fault.
        default: return "ERR STATE ";                                   // Fallback display label for other states.
    }
}

// Format live or frozen run duration in a fixed ten-character row; quantization affects only the
// displayed value.
static void Elapsed_Display(void) {
    unsigned long elapsed = Movement_Elapsed();                         // Get live/frozen run time already capped to fit the LCD field.
    unsigned int seconds;                                               // Whole seconds for fixed-position formatting.

    elapsed = elapsed / 200 * 200;                                      // Round only the display down to 0.2 s increments; route timing remains unchanged.
    seconds = (unsigned int)(elapsed / 1000);                           // Convert displayed elapsed milliseconds to whole seconds.
    strcpy(display_line[1], "T:000.0s  ");                              // Prepare the ten-character elapsed-time row.
    display_line[1][2] = seconds / 100 + '0';                           // Write hundreds of seconds.
    display_line[1][3] = seconds / 10 % 10 + '0';                       // Write tens of seconds.
    display_line[1][4] = seconds % 10 + '0';                            // Write units of seconds.
    display_line[1][6] = elapsed / 100 % 10 + '0';                      // Write the displayed tenths digit.
}

// Called from main when a display refresh is due. Combine route/calibration status, elapsed time,
// and raw detector rows.
void Motion_Display(void) {
    Sensor_Display();                                                   // Prepare raw detector rows first.
    strcpy(display_line[0], Movement_Title());                          // Replace the generic emitter title with route/calibration/fault status.
    if (Movement_Status() != P7_CALIBRATING) Elapsed_Display();         // During a run/stopped route show elapsed time; calibration retains the thumbwheel row.
    display_changed = TRUE;                                             // Ask Display_Process to transfer the prepared rows at its scheduled refresh.
}

void Carlson_StateMachine(void) { }                                     // Legacy empty hook; the P7 route is controlled by Movement_Process.
