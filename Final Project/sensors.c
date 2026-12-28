#include "msp430.h"
#include "Include/macros.h"
#include "Include/ports.h"
#include "Include/project7_config.h"
#include "Include/sensors.h"

extern volatile unsigned int ADC_Left_Detect;                           // Latest raw left result published by the ADC ISR.
extern volatile unsigned int ADC_Right_Detect;                          // Latest raw right result published by the ADC ISR.
extern volatile unsigned int ADC_Detector_Updates;                      // ADC pair version counter; changes only when another pair is published.

Sensor_Calibration sensor_calibration;                                  // Stored ambient, white, and black calibration for both detectors.

static Calibration_State calibration_state = CAL_AMBIENT_WAIT;          // Calibration prompt/capture stage; distinct from route and recovery states.
static unsigned long capture_started;                                   // Entry time for the current settling/capture deadline.
static unsigned long last_sample;                                       // Time of the last averaged calibration sample.
static unsigned long left_sum;                                          // Wide accumulator for multiple 12-bit left samples.
static unsigned long right_sum;                                         // Wide accumulator for multiple 12-bit right samples.
static unsigned int sample_count;                                       // Number of fresh pairs included in the current average.
static unsigned int last_sequence;                                      // Last pair consumed by calibration; avoids counting repeated measurements.

// Called by route, steering, calibration, and display. Briefly mask interrupts to copy a consistent
// raw detector pair and its publication version; restore the caller's previous interrupt state.
void Sensors_Read(Sensor_Readings *readings) {
    unsigned int saved = __get_SR_register();                           // Save whether interrupts were enabled before this atomic snapshot.

    __disable_interrupt();                                              // Prevent the ADC ISR from changing the pair/version while they are copied.
    readings->left = ADC_Left_Detect;                                   // Copy the published raw left reading into the caller's snapshot.
    readings->right = ADC_Right_Detect;                                 // Copy the matching published raw right reading.
    readings->sequence = ADC_Detector_Updates;                          // Copy the publication version together with the readings.
    __bis_SR_register(saved & GIE);                                     // Restore only the previous interrupt-enable state; do not enable nested interrupts accidentally.
}

// Private conversion for one detector. Subtract its own calibrated white, scale by its own
// black-white span, and clamp to 0..1000. Clipping can hide further changes above calibrated black.
static unsigned int Normalize(unsigned int reading, unsigned int white, unsigned int black) {
    long value;                                                         // Wide signed intermediate permits below-white readings without unsigned wrap.

    if (black <= white) return 0;                                       // Reject an inverted or zero calibration span before division.
    value = ((long)reading - (long)white) * P7_SENSOR_SCALE /           // Subtract this sensor's white baseline, then scale the remaining signal.
            ((long)black - (long)white);                                // Divide by this sensor's own black-white span, not the other detector's span.
    if (value < 0) return 0;                                            // Clip readings below calibrated white.
    if (value > P7_SENSOR_SCALE) return P7_SENSOR_SCALE;                // Clip above calibrated black; changes beyond this point no longer affect PD.
    return (unsigned int)value;                                         // Return a bounded 0..1000 normalized reading.
}

// Called after a raw pair snapshot. Independently normalize left and right so their unequal raw ADC
// offsets/spans can be compared by PD.
void Sensors_Normalize(const Sensor_Readings *raw, unsigned int *left, unsigned int *right) {
    *left = Normalize(raw->left, sensor_calibration.left_white, sensor_calibration.left_black);// Normalize the left sensor with its own stored calibration.
    *right = Normalize(raw->right, sensor_calibration.right_white, sensor_calibration.right_black);// Normalize right independently so unequal raw sensor responses are comparable.
}

// Called at boot or by SW2 while stopped. Turn the emitter off and wait for the ambient capture;
// calibration is retained, route-duration teaching is not.
void Calibration_Start(unsigned long now) {
    P2OUT &= ~IR_LED;                                                   // Disable the emitter during ambient calibration or after calibration completes/fails.
    Sensors_Set_Sampling(TRUE);                                         // Ambient capture needs the detectors with the emitter off.
    calibration_state = CAL_AMBIENT_WAIT;                               // Wait for SW2 with the sensors positioned for emitter-off ambient capture.
    capture_started = now;                                              // Start the settling or capture timeout for this event.
}

// Internal calibration transition. Clear sums/counts, remember the current ADC version, and start a
// timed fresh-sample capture.
static void Begin_Capture(Calibration_State next, unsigned long now) {
    Sensor_Readings readings;                                           // Local snapshot of the raw left/right detector pair and its publication version.

    Sensors_Read(&readings);                                            // Copy a consistent raw pair and version while briefly protecting against ADC ISR updates.
    last_sequence = readings.sequence;                                  // Require a NEW ADC publication before adding a calibration sample.
    left_sum = 0;                                                       // Discard the previous capture's left accumulated values.
    right_sum = 0;                                                      // Discard the previous capture's right accumulated values.
    sample_count = 0;                                                   // Restart the fresh-pair sample count.
    capture_started = now;                                              // Start the settling or capture timeout for this event.
    last_sample = now;                                                  // Start sample spacing from this timestamp.
    calibration_state = next;                                           // Activate the requested capture stage.
}

// Validate both black-white spans and emitter responses before allowing motion. It checks stored
// ambient values but normalization itself uses the white/black endpoints.
static unsigned char Calibration_Valid(void) {
    return ((long)sensor_calibration.left_black - (long)sensor_calibration.left_white >= P7_CAL_MIN_SPAN &&// Require useful left black/white contrast with signed arithmetic.
            (long)sensor_calibration.right_black - (long)sensor_calibration.right_white >= P7_CAL_MIN_SPAN &&// Require useful right black/white contrast independently.
            (long)sensor_calibration.left_ambient - (long)sensor_calibration.left_white >= P7_CAL_MIN_LIGHT_CHANGE &&// Check that emitter illumination changes the left white-surface signal.
            (long)sensor_calibration.right_ambient - (long)sensor_calibration.right_white >= P7_CAL_MIN_LIGHT_CHANGE);// Check the right emitter response; ambient is validated here, not subtracted during normalization.
}

// After enough fresh samples, store the current averaged calibration surface and advance to the
// next prompt or ready/error state.
static void Finish_Capture(unsigned long now) {
    unsigned int left = (unsigned int)(left_sum / P7_CAL_SAMPLES);      // Average the requested number of raw left samples.
    unsigned int right = (unsigned int)(right_sum / P7_CAL_SAMPLES);    // Average the matching raw right samples.

    switch (calibration_state) {                                        // Handle only the current calibration prompt/capture state.
        case CAL_AMBIENT_CAPTURE:                                       // Store or continue an emitter-OFF ambient capture, depending on this handler.
            sensor_calibration.left_ambient = left;                     // Save averaged emitter-off left signal for calibration validation.
            sensor_calibration.right_ambient = right;                   // Save averaged emitter-off right signal.
            P2OUT |= IR_LED;                                            // Enable the emitter before white/black calibration.
            capture_started = now;                                      // Start the settling or capture timeout for this event.
            calibration_state = CAL_LIGHT_SETTLE;                       // Wait for illumination and detector response to settle.
            break;                                                      // End this state's work for the current call.
        case CAL_WHITE_CAPTURE:                                         // Store or continue the emitter-ON white capture.
            sensor_calibration.left_white = left;                       // Store this detector's raw white baseline.
            sensor_calibration.right_white = right;                     // Store the right detector's separate white baseline.
            calibration_state = CAL_BLACK_WAIT;                         // Prompt the user to place both detectors on black before SW2.
            break;                                                      // End this state's work for the current call.
        case CAL_BLACK_CAPTURE:                                         // Store or continue the emitter-ON black capture.
            sensor_calibration.left_black = left;                       // Store this detector's raw black endpoint.
            sensor_calibration.right_black = right;                     // Store the right detector's separate raw black endpoint.
            calibration_state = Calibration_Valid() ? CAL_READY : CAL_ERROR; // Accept calibration only when both contrast and emitter-response checks pass.
            P2OUT &= ~IR_LED;                                           // Turn off illumination after calibration.
            Sensors_Set_Sampling(FALSE);                                // Power down the ADC until the poster handoff.
            break;                                                      // End this state's work for the current call.
        default:
            calibration_state = CAL_ERROR;                              // Reject the capture rather than using incomplete or stale calibration.
            P2OUT &= ~IR_LED;                                           // Turn off illumination after calibration.
            Sensors_Set_Sampling(FALSE);                                // Power down the ADC until the poster handoff.
            break;                                                      // End this state's work for the current call.
    }
}

// Nonblocking capture service. Accept fresh detector pairs at nominal 10 ms spacing and fail on
// timeout instead of averaging a frozen value.
static void Capture_Sample(unsigned long now) {
    Sensor_Readings readings;                                           // Local snapshot of the raw left/right detector pair and its publication version.

    if (now - capture_started >= P7_CAL_TIMEOUT_MS) {                   // Stop a calibration capture that takes too long to collect fresh data.
        calibration_state = CAL_ERROR;                                  // Reject the capture rather than using incomplete or stale calibration.
        P2OUT &= ~IR_LED;                                               // Turn off illumination after a capture timeout.
        Sensors_Set_Sampling(FALSE);                                    // Restart detector sampling only on a fresh calibration.
        return;                                                         // Return promptly to the caller; later main-loop passes continue the work.
    }
    if (now - last_sample < P7_CONTROL_MS) return;                      // Space calibration samples by at least the nominal 10 ms interval.
    Sensors_Read(&readings);                                            // Copy a consistent raw pair and version while briefly protecting against ADC ISR updates.
    if (readings.sequence == last_sequence) return;                     // Do not average the same ADC pair repeatedly.

    last_sequence = readings.sequence;                                  // Require a NEW ADC publication before adding a calibration sample.
    last_sample = now;                                                  // Start sample spacing from this timestamp.
    left_sum += readings.left;                                          // Accumulate the fresh raw left sample.
    right_sum += readings.right;                                        // Accumulate the fresh matching right sample.
    sample_count++;                                                     // Count this accepted detector pair once.
    if (sample_count >= P7_CAL_SAMPLES) Finish_Capture(now);            // Store the average and advance calibration after enough fresh pairs.
}

// Called by Movement_Process while calibrating. Interpret SW2 as ambient/white/black capture
// commands and advance timed sampling/settling steps.
void Calibration_Process(unsigned long now, unsigned char action) {
    switch (calibration_state) {                                        // Handle only the current calibration prompt/capture state.
        case CAL_AMBIENT_WAIT:                                          // Wait for the first SW2 request with the emitter off.
            if (action && now - capture_started >= P7_EMITTER_SETTLE_MS) // Require both SW2 and adequate emitter-off settling time.
                Begin_Capture(CAL_AMBIENT_CAPTURE, now);                // Clear accumulators and begin ambient sampling.
            break;                                                      // End this state's work for the current call.
        case CAL_LIGHT_SETTLE:                                          // The emitter was just enabled; leave it time to stabilize.
            if (now - capture_started >= P7_EMITTER_SETTLE_MS) calibration_state = CAL_WHITE_WAIT;// Show the white-surface prompt after the illumination settling interval.
            break;                                                      // End this state's work for the current call.
        case CAL_WHITE_WAIT:                                            // User must position both detectors over representative white.
            if (action) Begin_Capture(CAL_WHITE_CAPTURE, now);          // SW2 captures white; it does not teach any route timing.
            break;                                                      // End this state's work for the current call.
        case CAL_BLACK_WAIT:                                            // User must position both detectors over representative black.
            if (action) Begin_Capture(CAL_BLACK_CAPTURE, now);          // SW2 begins the black endpoint capture.
            break;                                                      // End this state's work for the current call.
        case CAL_AMBIENT_CAPTURE:                                       // Store or continue an emitter-OFF ambient capture, depending on this handler.
        case CAL_WHITE_CAPTURE:                                         // Store or continue the emitter-ON white capture.
        case CAL_BLACK_CAPTURE:                                         // Store or continue the emitter-ON black capture.
            Capture_Sample(now);                                        // Advance capture without blocking the main loop.
            break;                                                      // End this state's work for the current call.
        case CAL_ERROR:                                                 // Invalid calibration keeps the car unavailable for a run.
            if (action) Calibration_Start(now);                         // Allow SW2 to restart calibration from ambient.
            break;                                                      // End this state's work for the current call.
        case CAL_READY:                                                 // Calibration is complete; movement.c may accept a start.
            break;                                                      // End this state's work for the current call.
    }
}

Calibration_State Calibration_Status(void) { return calibration_state; } // LCD getter for the current calibration prompt.
unsigned char Calibration_Ready(void) { return calibration_state == CAL_READY; }// Movement can start only after successful calibration.
