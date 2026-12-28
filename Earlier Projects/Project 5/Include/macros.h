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
#define SW1                  (0x02) // P4.1
#define IOT_BOOT_CPU (0x10) // P5.4
#define UNUSED_PIN_55 (0x20) // P5.5
#define UNUSED_PIN_56 (0x40) // P5.6
#define UNUSED_PIN_57 (0x80) // P5.7
#define UNUSED_PIN_67 (0x80) // P6.7


#define TB2CCR0_INTERVAL     (2185)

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

#define IDLE                (0)
#define DO_CIRCLE           (1)
#define DO_FIGURE8          (2)
#define DO_TRIANGLE         (3)

// STRAIGHT
#define WHEEL_COUNT_TIME     (20)
#define RIGHT_COUNT_TIME     (14)
#define LEFT_COUNT_TIME      (16)
#define TRAVEL_DISTANCE      (40)
#define WAITING2START        (100)

//CIRCLE
#define WHEEL_COUNT_TIME_CIRCLE     (20)
#define RIGHT_COUNT_TIME_CIRCLE     (13)
#define LEFT_COUNT_TIME_CIRCLE      (2)
#define TRAVEL_DISTANCE_CIRCLE      (72)


// TRIANGLE
#define WHEEL_COUNT_TIME_TRI      (20)

// Straight Leg Calibration (Copy your best straight-line values here)
#define TRI_STRAIGHT_RIGHT        (15)
#define TRI_STRAIGHT_LEFT         (16)
#define TRI_STRAIGHT_TRAVEL       (12)

// Pivot Turn Calibration (~120 degrees)
#define TRI_TURN_OUTSIDE          (17)
#define TRI_TURN_INSIDE           (1)
#define TRI_TURN_TRAVEL           (8)
// FIGURE8
#define WHEEL_COUNT_TIME_FIG8      (20)
#define FIG8_MORE_CYCLES           (13)
#define FIG8_LESS_CYCLES           (2)
#define FIG8_FULL_CIRCLE_TRAVEL    (37)

