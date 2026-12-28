// Starting PWM values for calibration, not measured speed or angle guarantees.
#ifndef DRIVE_CONFIG_H
#define DRIVE_CONFIG_H

#define DRIVE_FORWARD_RIGHT_DUTY (50000) // Approximately 100% of the existing 50005-count PWM period.
#define DRIVE_FORWARD_LEFT_DUTY  (50000) // Adjust independently if the car veers during forward travel.
#define DRIVE_REVERSE_RIGHT_DUTY (20000) // Calibrate reverse travel independently of forward travel.
#define DRIVE_REVERSE_LEFT_DUTY  (20000)
#define DRIVE_PIVOT_DUTY         (15000) // About 30%; keep fixed while measuring turn durations.
#define DRIVE_SETTLE_MS          (110UL) // Cover the existing 100 ms reversal requirement plus one 10 ms tick.
#define DRIVE_POWER_TIMEOUT_MS   (10000UL) // Bound the wait for the existing DAC command ramp.

#endif
