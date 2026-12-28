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
#define FALSE                (0x00)
#define SW1                  (0x02) // P4.1
#define IOT_BOOT_CPU         (0x10) // P5.4
#define UNUSED_PIN_55        (0x20) // P5.5
#define UNUSED_PIN_56        (0x40) // P5.6
#define UNUSED_PIN_57        (0x80) // P5.7
#define UNUSED_PIN_67        (0x80) // P6.7
#define RESET_REGISTER       (0x0000)

// Timer Configuration Definitions
#define TB2CCR0_INTERVAL        (2185)
#define TB0CCR0_INTERVAL        (25000)      // 50ms interval (8MHz / 2 / 8 / 20)
#define TB0CCR1_INTERVAL        (25000)      // 50ms debounce tick
#define TB0CCR2_INTERVAL        (25000)      // 50ms debounce tick

// Timing Counts (based on 50ms ticks)
#define BLINK_RATE_500MS        (10)         // 10 * 50ms = 500ms
#define DISPLAY_RATE_200MS      (4)          // 4 * 50ms = 200ms
#define DEBOUNCE_TIME_1000MS    (20)         // 20 * 50ms = 1000ms debounce
#define TIME_SEQ_MAX            (250)        // Sequence reset limit

// Time Sequence Rates & Case Labels
#define Time_Sequence_Rate       (50)                               // 50 milliseconds base tick
#define S1250                    (1250 / Time_Sequence_Rate)        // 25 counts (1.25s)
#define S1000                    (1000 / Time_Sequence_Rate)        // 20 counts (1.00s)
#define S750                     (750  / Time_Sequence_Rate)        // 15 counts (0.75s)
#define S500                     (500  / Time_Sequence_Rate)        // 10 counts (0.50s)
#define S250                     (250  / Time_Sequence_Rate)        // 5 counts (0.25s)

// Display & Line Constants
#define LINE_ONE                (0)
#define LINE_TWO                (1)
#define LINE_THREE              (2)
#define LINE_FOUR               (3)
#define BLANK_LINE              ("          ") // 10 spaces
#define CHAR_NULL                (0)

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

// Project 6: Timer B0 must tick every 50 ms
#define P6_BLACK_THRESHOLD      (1500)
#define P6_START_TICKS          (20)    // 1 s
#define P6_PAUSE_TICKS          (80)    // 4 s
#define P6_TURN_TIMEOUT_TICKS   (120)   // 6 s max turn
#define P6_SENSOR_STABLE_TICKS  (2)     // 100 ms confirmation
#define P6_IDLE                (0)
#define P6_WAIT                (1)
#define P6_FORWARD             (2)
#define P6_PAUSE               (3)
#define P6_TURN                (4)
#define P6_DONE                (5)
#define P6_ERROR               (6)
#define P6_BACK_UP              (99)
#define P6_PAUSE_2              (98)

#define P6_LEFT_TURN_THRESHOLD 2000
#define P6_OVERDRIVE 97
