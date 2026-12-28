// Each value is a bit mask within its named port, not a physical package-pin number.
// For example R_FORWARD is bit 1 of Port 6. These established board mappings are unchanged.

//------------------------------------------------------------------------------
// File: ports.h
// Description: This header file contains the function prototypes for the port
//              initialization routines used to configure the microcontroller pins.
// Date: September 2026
// Name: Camden Leibee
// Compiler: Code Composer Version CCS12.4.0.00007_win64
// Globals Defined: None
//------------------------------------------------------------------------------

// Port 1 Pins
#define RED_LED                (0x01) // 1.0 RED LED 0
#define V_A1_SEEED              (0x02) // 1.1 A1_SEED
#define V_DETECT_L             (0x04) // 1.2 V_DETECT_L
#define V_DETECT_R             (0x08) // 1.3 V_DETECT_R
#define A4_SEEED               (0x010)// 1.5 A4_SEEED
#define V_THUMB                (0x20) // 1.5 V_THUMB
#define UCA0RXD                (0x40) // 1.6 Back Channel UCA0RXD
#define UCA0TXD                (0x80) // 1.7 Back Channel UCA0TXD

// Port 2 Pins
#define SLOW_CLK               (0x01) // 2.0 Slow Clock
#define CHECK_BAT              (0x02) // 2.1 CHECK_BAT
#define IR_LED                 (0x04) // 2.2 IR_LED
#define SW2                    (0x08) // 2.3 SW2
#define IOT_RUN_CPU            (0x10) // 2.4 IOT_RUN_CPU
#define DAC_ENB                (0x20) // 2.5 DAC_ENB
#define LFXOUT                 (0x40) // 2.6 Back Channel UCA0RXD
#define LFXIN                  (0x80) // 2.7 Back Channel UCA0TXD

// Port 3 Pins
#define TEST_PROBE             (0x01) // 3.0 TEST PROBE
#define OA2O                   (0x02) // 3.1 OA2O
#define OA2N                   (0x04) // 3.2 Photodiode Circuit
#define OA2P                   (0x08) // 3.3 Photodiode Circuit
#define SMCLK_OUT              (0x10) // 3.4 SMCLK
#define DAC_CNTL               (0x20) // 3.5 DAC_CNTL
#define IOT_LINK_GRN           (0x40) // 3.6 IOT_LINK_GRN
#define IOT_EN                 (0x80) // 3.7 IOT_EN              1

// Port 4 Pins
#define RESET_LCD              (0x01) // 4.0 RESET_LCD
#define SW1                    (0x02) // 4.1 SW1
#define UCA1RXD                (0x04) // 4.2 Back Channel UCA1RXD
#define UCA1TXD                (0x08) // 4.3 Back Channel UCA1TXD
#define UCB1_CS_LCD            (0x10) // 4.4 Chip Select
#define UCB1CLK                (0x20) // 4.5 SPI mode - clock output�UCB1CLK
#define UCB1SIMO               (0x40) // 4.6 UCB1SIMO
#define UCB1SOMI               (0x80) // 4.7 UCB1SOMI

// Port 5 Pins
#define V_BAT                  (0x01) // 5.0 V_BAT
#define V_5_0                  (0x02) // 5.1 V_5_0
#define V_DAC                  (0x04) // 5.2 V_DAC
#define V_3_3                  (0x08) // 5.3 V_3_3
#define IOT_BOOT               (0x10) // 5.4 IOT_BOOT           1

// Port 6 Pins
// PWM channels are offset from pin numbers: P6.0 = TB3.1 through P6.4 = TB3.5.
#define LCD_BACKLITE           (0x01) // P6.0
#define R_FORWARD              (0x02) // P6.1
#define R_REVERSE              (0x04) // P6.2
#define L_FORWARD              (0x08) // P6.3
#define L_REVERSE              (0x10) // P6.4
#define P6_5                   (0x20) // P6.5
#define GRN_LED                (0x40) // P6.6

