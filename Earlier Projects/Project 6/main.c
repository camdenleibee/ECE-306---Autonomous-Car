//------------------------------------------------------------------------------
//
//  Description: This file contains the Main Routine - "While" Operating System
//
//  Jim Carlson
//  Jan 2023
//  Built with Code Composer Version: CCS12.4.0.00007_win64
//------------------------------------------------------------------------------

//------------------------------------------------------------------------------
#include  "msp430.h"
#include  <string.h>
#include  "include\functions.h"
#include  "Include\LCD.h"
#include  "include\ports.h"
#include  "include\macros.h"
#include  "Include\movement.h"



// Function Prototypes
void main(void);
void Init_Ports(void);
void Init_Conditions(void);
void Display_Process(void);
void Init_LEDs(void);
void Carlson_StateMachine(void);


  // Global Variables
volatile char slow_input_down;
char display_line[4][11];
char *display[4];
volatile unsigned char display_changed;
volatile unsigned char update_display;
volatile unsigned int update_display_count;
volatile unsigned int Time_Sequence;
volatile unsigned int Last_Time_Sequence;
volatile char one_time;
unsigned int test_value;
char chosen_direction;
char change;

// ADC
volatile unsigned int ADC_Thumb;
volatile unsigned int ADC_Channel = 0;

volatile unsigned int p6_ticks = 0;

volatile unsigned char start_requested = FALSE;


// Debouncing
volatile unsigned char sw1_debounce_active = 0;
volatile unsigned char sw2_debounce_active = 0;
volatile unsigned int sw1_debounce_count = 0;
volatile unsigned int sw2_debounce_count = 0;

unsigned int cycle_time = 0;
unsigned int time_change = 0;

// State Machine Variables
unsigned int shape_sequence = DO_CIRCLE;
char state = WAIT;
char event = NONE;

// Variables for Hex Conversion
volatile unsigned char thousands;
volatile unsigned char hundreds;
volatile unsigned char tens;
volatile unsigned char ones;

// Sub-counters for wheel balancing
unsigned int delay_start = 0;
unsigned int right_motor_count = 0;
unsigned int left_motor_count = 0;
unsigned int segment_count = 0;

unsigned int wheel_move;
char forward;



//void main(void){
void main(void){
    WDTCTL = WDTPW | WDTHOLD;   // stop watchdog timer

//------------------------------------------------------------------------------
// Main Program
// This is the main routine for the program. Execution of code starts here.
// The operating system is Back Ground Fore Ground.
//
//------------------------------------------------------------------------------
  PM5CTL0 &= ~LOCKLPM5;
// Disable the GPIO power-on default high-impedance mode to activate
// previously configured port settings

  Init_Ports();                        // Initialize Ports
    Init_Clocks();                       // Initialize Clock System
    Init_Conditions();                   // Initialize Variables and Initial Conditions
    Init_Timer_B0();                     // Initialize Timers
    Init_ADC();                          // Initialize ADC for Thumb Wheel / Detectors
    Init_LCD();                          // Initialize LCD

//P2OUT &= ~RESET_LCD;
  // Place the contents of what you want on the display, in between the quotes
// Limited to 10 characters per line
  strcpy(display_line[0], "   NCSU   ");
  strcpy(display_line[1], " WOLFPACK ");
  strcpy(display_line[2], "  ECE306  ");
  strcpy(display_line[3], "  GP I/O  ");
  display_changed = TRUE;


  wheel_move = 0;
  forward = TRUE;

  Init_LEDs();

  enable_interrupts();

  P6OUT |= LCD_BACKLITE;
//------------------------------------------------------------------------------
// Begining of the "While" Operating System
//------------------------------------------------------------------------------
  while(ALWAYS) {                      // Can the Operating system run
      while(ALWAYS) {

          if (start_requested) {
              start_requested = FALSE;
              Start_Sequence();
          }

          Sequence_Process();

          if (update_display) {
              Motion_Display();        // Formats all sensor strings
              }

          Display_Process();

          P3OUT ^= TEST_PROBE;         // Toggles test probe on Port 3

          if (Last_Time_Sequence != Time_Sequence) {
              Last_Time_Sequence = Time_Sequence;
              cycle_time++;
              time_change = 1;
          }
      }
  }
//------------------------------------------------------------------------------

}




