//------------------------------------------------------------------------------
// File: macros.h
// Description: This header file contains the global macro definitions used
//              throughout the project. It replaces magic numbers with readable
//              constants for hardware pins, states, and logic levels.
// Date: September 2026
// Name: Camden Leibee
// Compiler: Code Composer Version CCS12.4.0.00007_win64
// Globals Defined: None
//------------------------------------------------------------------------------


#define ALWAYS                  (1)
#define RESET_STATE             (0)
#define RED_LED              (0x01) // RED LED 0
#define GRN_LED              (0x40) // GREEN LED 1
#define TEST_PROBE           (0x01) // 0 TEST PROBE
#define TRUE                 (0x01) //
#define IOT_BOOT_CPU (0x10) // P5.4
#define UNUSED_PIN_55 (0x20) // P5.5
#define UNUSED_PIN_56 (0x40) // P5.6
#define UNUSED_PIN_57 (0x80) // P5.7
#define UNUSED_PIN_67 (0x80) // P6.7

//Movement
#define NONE                 ('N')
#define STRAIGHT             ('L')
#define CIRCLE               ('C')
#define FIGURE8              ('F')
#define TRIANGLE             ('T')

#define WAIT                 ('W')
#define START                ('S')
#define RUN                  ('R')
#define END                  ('E')

#define WHEEL_COUNT_TIME     (10)
#define RIGHT_COUNT_TIME     (7)
#define LEFT_COUNT_TIME      (8)
#define TRAVEL_DISTANCE      (2)
#define WAITING2START        (50)
