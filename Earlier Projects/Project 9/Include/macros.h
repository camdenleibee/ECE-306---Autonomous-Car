#ifndef MACROS_H
#define MACROS_H

// Shared hardware, timer, PWM, and DAC constants. P7 tuning is in project7_config.h.
#define ALWAYS                  (1)
#define RESET_STATE             (0)
#define RED_LED              (0x01) // RED LED 0
#define GRN_LED              (0x40) // GREEN LED 1
#define TEST_PROBE           (0x01) // 0 TEST PROBE
#define TRUE                 (0x01) //
#define FALSE                (0x00)
#define SW1                  (0x02) // P4.1
#define IOT_BOOT_CPU         (0x10) // P5.4
#define UNUSED_PIN_55        (0x20) // P5.5
#define UNUSED_PIN_56        (0x40) // P5.6
#define UNUSED_PIN_57        (0x80) // P5.7
#define UNUSED_PIN_67        (0x80) // P6.7
#define RESET_REGISTER       (0x0000)

#define IOT_RESET_WAIT_MS (110UL) // 100 ms minimum plus one 10 ms tick to cover timer-phase uncertainty.


#define TB0CCR0_INTERVAL        (25000)      // 50ms interval (8MHz / 2 / 8 / 20)
#define TB0CCR1_INTERVAL        (25000)      // 50ms debounce tick
#define TB0CCR2_INTERVAL        (25000)      // 50ms debounce tick
#define DISPLAY_RATE_200MS      (4)          // 4 * 50ms = 200ms

#define PWM_PERIOD              (TB3CCR0)
#define LCD_BACKLITE_DIMING      (TB3CCR1)
#define RIGHT_FORWARD_SPEED     (TB3CCR2)
#define RIGHT_REVERSE_SPEED     (TB3CCR3)
#define LEFT_FORWARD_SPEED      (TB3CCR4)
#define LEFT_REVERSE_SPEED      (TB3CCR5)

#define WHEEL_PERIOD            (50005)
#define WHEEL_OFF               (0)
#define SLOW                    (35000)
#define PERCENT_90              (45000)
#define RIGHT_FORWARD_BASE      (45000)
#define LEFT_FORWARD_BASE       (45000)

#define DAC_Begin               (2725)  // Fixed starting number
#define DAC_Limit               (1680)  // Lower permitted boundary; ramp stops at DAC_Adjust
#define DAC_Adjust              (1685)  // Fixed final number
#define DAC_Step                (100)

#define ADC_REFERENCE_MV         (3300)  // Nominal AVCC; calibrate against a meter
#define ADC_FULL_SCALE           (4095)
#define V_DAC_TOP_OHMS           (10000)
#define V_DAC_BOTTOM_OHMS        (5110)

#endif
