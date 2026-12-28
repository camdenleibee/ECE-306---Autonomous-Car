// Starting PWM values for calibration, not measured speed or angle guarantees.
#ifndef DRIVE_CONFIG_H
#define DRIVE_CONFIG_H

#define DRIVE_FORWARD_RIGHT_DUTY (50000) // Keep the right wheel at the existing 80% forward duty.
#define DRIVE_FORWARD_LEFT_DUTY  (42000) // Reduce the left wheel duty to correct rightward drift.
#define DRIVE_REVERSE_RIGHT_DUTY (20000) // Calibrate reverse travel independently of forward travel.
#define DRIVE_REVERSE_LEFT_DUTY  (20000)
#define DRIVE_PIVOT_DUTY         (30000) // About 30%; keep fixed while measuring turn durations.
#define DRIVE_SETTLE_MS          (110UL) // Cover the existing 100 ms reversal requirement plus one 10 ms tick.
#define DRIVE_POWER_TIMEOUT_MS   (10000UL) // Bound the wait for the existing DAC command ramp.

#define DRIVE_NETWORK_SHOW_MS    (2000UL) // Give the operator time to read SSID and IP after calibration.
#define POSTER_INSPECTION_MS     (5000UL) // Stopped TA inspection window between poster phases.
#define POSTER_FIND_TIMEOUT_MS   (4000UL) // Bound the IR-on forward search after reaching the poster.
#define POSTER_TO_CIRCLE_MS      (5000UL) // Tune from aligned start to first circle entry on the real poster.
#define POSTER_EXIT_TURN_DUTY    DRIVE_PIVOT_DUTY // Use the calibrated timed-drive pivot power.
#define POSTER_EXIT_CW_MS        (640UL) // Measured 90-degree right pivot at DRIVE_PIVOT_DUTY.
#define POSTER_EXIT_CCW_MS       (600UL) // Measured 90-degree left pivot at DRIVE_PIVOT_DUTY.
#define POSTER_EXIT_DRIVE_MS     (4000UL) // Measure and tune for more than 2 ft from the circle.

#endif
