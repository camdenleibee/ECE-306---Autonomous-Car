#ifndef PROJECT7_CONFIG_H
#define PROJECT7_CONFIG_H

#define P7_CONTROL_MS                (10)                      // Control/software clock interval; keep matched to B1 counts.
#define P7_CONTROL_COUNTS            (1249)                    // B1: (1249+1)/125000 = 10 ms.
#define P7_ADC_TIMEOUT_MS            (100)                     // Stop if detector publications freeze.
#define P7_CONTROL_TIMEOUT_MS        (100)                     // Stop if steering is serviced too late.
#define P7_DIRECTION_DEAD_MS         (100)                     // Minimum stopped time before reversing a wheel.
#define P7_BUTTON_TICKS              (2)                       // B0 debounce intervals.

#define P7_CAL_SAMPLES               (20)                      // Fresh pairs averaged per calibration surface.
#define P7_EMITTER_SETTLE_MS         (100)                     // Wait after changing emitter state.
#define P7_CAL_MIN_SPAN              (400)                     // Required raw black-white contrast.
#define P7_CAL_MIN_LIGHT_CHANGE      (100)                     // Required raw emitter response.
#define P7_CAL_TIMEOUT_MS            (2000)                    // Maximum time for one calibration capture.
#define P7_SENSOR_SCALE              (1000)                    // Calibrated white=0, black=1000; clipped.
#define P7_BLACK_LEVEL               (500)                     // Either sensor reaches this: initial tape contact.
#define P7_WHITE_LEVEL               (450)                     // Either sensor below this: initial contact left.

#define P7_DIFFERENCE_TARGET         (0)                       // Desired normalized right-minus-left balance.
#define P7_ERROR_DEADBAND            (25)                      // Ignore errors within +/- this value.
#define P7_FILTER_DIVISOR            (2)                       // 2 moves each filter halfway toward its new reading.
#define P7_KP                        (200)                     // Proportional gain; stronger correction for a given error.
#define P7_KD                        (10)                      // Derivative gain; responds to error change.
#define P7_GAIN_DIVISOR              (1)                       // Integer scaling of the combined P and D terms.
#define P7_MAX_CORRECTION            (35000)                   // Maximum signed one-wheel duty reduction.
#define P7_CORRECTION_STEP           (10000)                   // Maximum correction change per control update.
#define P7_PWM_MIN                   (10000)                   // PD duty floor; not a stall guarantee.
#define P7_PWM_MAX                   (48000)                   // PD duty ceiling, below WHEEL_PERIOD.

#define P7_LINE_LOST_LEVEL           (200)                     // Both readings below this starts recovery.
#define P7_REACQUIRE_LEVEL           (650)                     // Both readings must reach this to finish recovery.
#define P7_RECOVERY_DUTY             (20000)                   // Emergency pivot duty; one wheel reverses.
#define P7_RECOVERY_TIMEOUT_MS       (3000)                    // One deadline for the complete recovery attempt.

#define P7_TRAVEL_CLOCKWISE          (1)                       // 1=CW route/exit; 0=CCW.
#define P7_START_WAIT_MS             (1000)                    // Delay after SW1; DAC must also be ready.
#define P7_INTERCEPT_PAUSE_MS        (4000)                    // Stopped pause after the forward overrun.
#define P7_SETTLE_MS                 (500)                     // Stopped chassis settling and reversal wait.
#define P7_DAC_TIMEOUT_MS            (5000)                    // Maximum wait for DAC command-ramp completion.
#define P7_APPROACH_TIMEOUT_MS       (30000)                   // Maximum forward search time.
#define P7_APPROACH_ADVANCE_MS       (120)                     // Forward overrun after first tape contact.

#define P7_ALIGN_DUTY                (15000)                   // Initial pivot and alignment correction duty.
#define P7_ALIGN_BLACK_LEVEL         (800)                     // Both readings required for alignment.
#define P7_ALIGN_CONFIRM_MS          (120)                     // Required stopped both-black confirmation time.
#define P7_ALIGN_ADJUST_MS           (80)                      // Maximum duration of one alignment correction pulse.
#define P7_ALIGN_TOTAL_TIMEOUT_MS    (12000)                   // Total alignment deadline including pulses/waits.
#define P7_ALIGN_TIMEOUT_MS          (5000)                    // Initial continuous sweep limit before small corrections.

#define P7_EXIT_DUTY                 (SLOW)                    // Final inward pivot duty.
#define P7_LAP_COUNT                 (2)                       // Timed lap intervals, not measured physical laps.
#define P7_LAP_TIME_MS               (20000)                   // Estimated duration per lap; includes recovery.
#define P7_EXIT_TURN_MS              (400)                     // Fixed inward pivot duration.
#define P7_CENTER_DRIVE_MS           (2000)                    // Fixed forward duration toward center.
#define P7_DISPLAY_MAX_MS            (999800)                  // Maximum displayed time only.

// Keep only basic arithmetic and hardware-duty checks.
#if (P7_FILTER_DIVISOR <= 0) || (P7_GAIN_DIVISOR <= 0)
#error PD divisors must be positive
#endif
#if (P7_PWM_MIN < 0) || (P7_PWM_MIN > P7_PWM_MAX) || (P7_PWM_MAX >= WHEEL_PERIOD) || (P7_MAX_CORRECTION <= 0) || (P7_CORRECTION_STEP <= 0)
#error Invalid PD duty or correction limits
#endif

#endif
