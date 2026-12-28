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

unsigned int cycle_time = 0;
unsigned int time_change = 0;

// State Machine Variables
unsigned int shape_sequence = DO_CIRCLE;
char state = WAIT;
char event = NONE;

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
  Init_Timers();                       // Initialize Timers
  Init_LCD();                          // Initialize LCD
//P2OUT &= ~RESET_LCD;
  // Place the contents of what you want on the display, in between the quotes
// Limited to 10 characters per line
  strcpy(display_line[0], "   NCSU   ");
  strcpy(display_line[1], " WOLFPACK ");
  strcpy(display_line[2], "  ECE306  ");
  strcpy(display_line[3], "  GP I/O  ");
  display_changed = TRUE;
//  Display_Update(0,0,0,0);

  wheel_move = 0;
  forward = TRUE;


 //------------------------------------------------------------------------------
 // Begining of the "While" Operating System
 //------------------------------------------------------------------------------


//------------------------------------------------------------------------------
// Begining of the "While" Operating System
//------------------------------------------------------------------------------
  while(ALWAYS) {                      // Can the Operating system run
    Carlson_StateMachine();            // Run a Time Based State Machine
    Switches_Process();                // Check for switch state change
    Button_Process();                  // Check if button was presssed
    Display_Process();                 // Update Display
    P3OUT ^= TEST_PROBE;               // Change State of TEST_PROBE OFF

    if(Last_Time_Sequence != Time_Sequence){
    Last_Time_Sequence = Time_Sequence;
    cycle_time++;
    time_change = 1;
    }


    // Call active state machine
    switch(event){
        case STRAIGHT:      // Straight
            Run_Straight();
            break;
        case CIRCLE:        // Circle
            Run_Circle();
            break;
        case FIGURE8:       // Figure8
            Run_Figure8();
            break;
        case TRIANGLE:
            Run_Triangle();
            break;
        default:
            break;
    }
  }
//------------------------------------------------------------------------------

}




