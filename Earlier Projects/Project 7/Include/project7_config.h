#ifndef PROJECT7_CONFIG_H
#define PROJECT7_CONFIG_H

#define P7_CONTROL_MS                (10)                               // 10 ms software-clock/control interval; do not change without matching timer counts and reviewing all timing dependencies.
#define P7_CONTROL_COUNTS            (1249)                             // B1 CCR0: (1249+1)/125000 = 10 ms; must match CONTROL_MS.
#define P7_ADC_TIMEOUT_MS            (100)                              // Stop if no fresh detector pair is observed for 100 ms.
#define P7_CONTROL_TIMEOUT_MS        (100)                              // Stop if foreground steering service is delayed by 100 ms.
#define P7_MOTOR_LEASE_TICKS          (20)                              // Independent B1 watchdog: 20 ticks = 200 ms without foreground renewal.
#define P7_DIRECTION_DEAD_MS          (100)                             // Minimum stopped interval before a wheel changes between forward and reverse.
#define P7_BUTTON_TICKS              (2)                                // Two B0 debounce intervals before re-enabling a switch interrupt.

#define P7_CAL_SAMPLES               (20)                               // Fresh samples averaged per calibration capture; more samples take longer.
#define P7_EMITTER_SETTLE_MS         (100)                              // Wait after an emitter change before accepting calibration data.
#define P7_CAL_MIN_SPAN              (400)                              // Require each raw black-minus-white calibration span to be at least 400 counts.
#define P7_CAL_MIN_LIGHT_CHANGE      (100)                              // Require emitter-on white to differ from emitter-off ambient by at least 100 raw counts.
#define P7_CAL_TIMEOUT_MS            (2000)                             // Abort a calibration capture if fresh samples do not arrive within 2 seconds.
#define P7_SENSOR_SCALE              (1000)                             // Each detector's calibrated white maps to 0 and black maps to 1000; values are clipped.
#define P7_BLACK_LEVEL               (500)                              // Initial approach contact threshold in normalized units; either detector can trigger stopping.
#define P7_WHITE_LEVEL               (450)                              // Alignment departure threshold; either detector at or below 450 arms reacquisition.

#define P7_DIFFERENCE_TARGET         (0)                                // Desired NORMALIZED right-minus-left balance; use observed desired-position values, not raw ADC difference.
#define P7_ERROR_DEADBAND            (25)                               // Treat error within +/-25 as zero; larger values reduce small corrections but tolerate more offset.
#define P7_FILTER_DIVISOR            (2)                                // 2 moves each filter halfway toward a new reading; larger values smooth more but respond later.
#define P7_KP                        (250)                              // Retained user gain: steady error 125 requests 25000 correction; 175 requests 35000.
#define P7_KD                        (10)                               // PWM correction per nominal-interval error change; increase cautiously to damp weaving, not fix wrong steering sign.
#define P7_GAIN_DIVISOR              (1)                                // Integer scale factor dividing the combined P and D terms.
#define P7_MAX_CORRECTION            (35000)                            // Retained user limit: 45000 baseline minus 35000 gives the 10000 inside-wheel floor.
#define P7_CORRECTION_STEP           (15000)                            // At 10 ms updates, a 35000 demand can develop in four updates instead of 35.
#define P7_PWM_MIN                   (10000)                            // Retained user floor; lower than the tested 15000, so stop immediately if a wheel stalls.
#define P7_PWM_MAX                   (48000)                            // PD duty ceiling below WHEEL_PERIOD; no normal PD wheel exceeds it.

#define P7_LINE_LOST_LEVEL           (200)                              // Retained user threshold: recovery starts only when BOTH normalized readings fall below 200.
#define P7_REACQUIRE_LEVEL           (650)                              // Recovery requires BOTH readings at least 650 before stopping/rechecking and resuming PD.
#define P7_RECOVERY_DUTY             (20000)                            // Meets the existing recovery build guard;
#define P7_RECOVERY_TIMEOUT_MS       (3000)                             // One 3-second deadline covers the entire search, all stopped waits, and rechecks.

#define P7_TRAVEL_CLOCKWISE          (1)                                // 1=CW initial alignment and inward exit; 0=CCW; does not invert the PD error sign.
#define P7_START_WAIT_MS             (1000)                             // Minimum SW1-to-approach delay; DAC_ready is a separate requirement.
#define P7_INTERCEPT_PAUSE_MS        (4000)                             // Stopped pause after the first tape contact, before initial rotation.
#define P7_SETTLE_MS                 (500)                              // Stopped chassis-settling interval after alignment and around final pivots; must preserve reversal dead time.
#define P7_DAC_TIMEOUT_MS            (5000)                             // Maximum startup wait for DAC_ready; the flag confirms a command ramp, not measured voltage.
#define P7_APPROACH_TIMEOUT_MS       (30000)                            // Maximum forward search time before ERR FIND.
#define P7_APPROACH_ADVANCE_MS       (120)                              // Continue forward this long after FIRST black contact, then stop before alignment; tune in small steps.

#define P7_ALIGN_DUTY                (15000)                            // Initial rotation duty, reduced from 35000; increase slightly if it stalls, stop immediately if not turning.
#define P7_ALIGN_BLACK_LEVEL         (800)                              // BOTH sensors must reach 800/1000 to end alignment and pass stopped confirmation.
#define P7_ALIGN_CONFIRM_MS          (120)                              // Observed both-near-black duration required AFTER settling; any failing fresh pair resets it.
#define P7_ALIGN_ADJUST_MS           (80)                                // One fine-alignment pivot duration; reduce if each correction overshoots.
#define P7_ALIGN_TOTAL_TIMEOUT_MS    (12000)                             // Safety deadline across initial rotation, pulses, and stopped checks.
#define P7_ALIGN_TIMEOUT_MS          (5000)                             // Maximum continuous initial sweep before stopped fine adjustments; not a measured turn angle.

#define P7_EXIT_DUTY                 (SLOW)                             // Final inward-pivot PWM; independent of the initial alignment and emergency-search duties.
#define P7_LAP_COUNT                 (2)                                // Number of timed lap intervals; the code does not sense completed physical laps.
#define P7_LAP_TIME_MS               (21500)                            // Estimated milliseconds per lap; 21500*2 = 43000 ms following, including recovery.
#define P7_EXIT_TURN_MS              (400)                              // Fixed inward-pivot duration in ms; increase/decrease to adjust final turn angle experimentally.
#define P7_CENTER_DRIVE_MS           (2000)                             // Fixed forward duration toward the presumed center; actual distance depends on motor conditions.
#define P7_DISPLAY_MAX_MS            (999800)                           // Cap displayed run time at 999.8 seconds without changing route timing.

#if (P7_TRAVEL_CLOCKWISE != 0 && P7_TRAVEL_CLOCKWISE != 1)
#error Travel direction must be 0 or 1
#endif
#if (P7_FILTER_DIVISOR < 1) || (P7_GAIN_DIVISOR < 1) || (P7_KP < 0) || (P7_KD < 0) || (P7_ERROR_DEADBAND < 0) || (P7_DIFFERENCE_TARGET <= -P7_SENSOR_SCALE) || (P7_DIFFERENCE_TARGET >= P7_SENSOR_SCALE)
#error Invalid PD settings
#endif
#if (P7_PWM_MIN <= 0) || (P7_PWM_MAX >= WHEEL_PERIOD) || (P7_PWM_MIN > P7_PWM_MAX) || (P7_MAX_CORRECTION <= 0) || (P7_CORRECTION_STEP <= 0)
#error Invalid PWM limits
#endif
#if (RIGHT_FORWARD_BASE < P7_PWM_MIN) || (LEFT_FORWARD_BASE < P7_PWM_MIN) || (RIGHT_FORWARD_BASE > P7_PWM_MAX) || (LEFT_FORWARD_BASE > P7_PWM_MAX) || (P7_MAX_CORRECTION > RIGHT_FORWARD_BASE - P7_PWM_MIN) || (P7_MAX_CORRECTION > LEFT_FORWARD_BASE - P7_PWM_MIN)
#error PD baselines and minimum duty must allow the complete configured correction on either wheel
#endif
#if (P7_RECOVERY_DUTY < 20000) || (P7_RECOVERY_DUTY > P7_PWM_MAX) || (P7_ALIGN_DUTY < P7_PWM_MIN) || (P7_ALIGN_DUTY > P7_PWM_MAX) || (P7_EXIT_DUTY < P7_PWM_MIN) || (P7_EXIT_DUTY > P7_PWM_MAX)
#error Recovery duty must be at least 20000; alignment and exit duties must meet normal PWM limits
#endif
#if (P7_LINE_LOST_LEVEL <= 0) || (P7_REACQUIRE_LEVEL <= P7_LINE_LOST_LEVEL) || (P7_REACQUIRE_LEVEL > P7_SENSOR_SCALE) || (P7_ALIGN_BLACK_LEVEL < P7_REACQUIRE_LEVEL) || (P7_ALIGN_BLACK_LEVEL > P7_SENSOR_SCALE)
#error Invalid line thresholds
#endif
#if (P7_SETTLE_MS < P7_DIRECTION_DEAD_MS) || (P7_ALIGN_CONFIRM_MS < P7_CONTROL_MS) || (P7_ALIGN_ADJUST_MS < P7_CONTROL_MS) || (P7_ALIGN_ADJUST_MS > 500) || (P7_ALIGN_TOTAL_TIMEOUT_MS <= P7_ALIGN_TIMEOUT_MS + P7_SETTLE_MS + P7_ALIGN_CONFIRM_MS) || (P7_RECOVERY_TIMEOUT_MS <= 2 * P7_DIRECTION_DEAD_MS) || (P7_ALIGN_TIMEOUT_MS <= P7_SETTLE_MS + P7_ALIGN_CONFIRM_MS)
#error Invalid stopped waits or search deadlines
#endif
#if (P7_APPROACH_ADVANCE_MS < 0) || (P7_APPROACH_ADVANCE_MS > 500)
#error Approach advance must be between 0 and 500 ms
#endif
#if (P7_LAP_TIME_MS < 3000) || (P7_LAP_TIME_MS > 300000) || (P7_LAP_COUNT < 1) || (P7_LAP_COUNT > 2) || (P7_EXIT_TURN_MS <= 0) || (P7_EXIT_TURN_MS > 3000) || (P7_CENTER_DRIVE_MS <= 0) || (P7_CENTER_DRIVE_MS > 5000)
#error Fixed route times must be positive and within safe test bounds
#endif

#endif
