// Foreground loop: consume SW1 requests, advance movement, and refresh the display.
// Timer/ADC/port interrupts keep background timing and sensor readings up to date.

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
#include  "Include/motors.h"



// Function Prototypes
void main(void);
void Init_Ports(void);
void Init_Conditions(void);
// Consume the 200 ms display request and transmit the prepared text only when needed.
void Display_Process(void);
void Init_LEDs(void);
void Carlson_StateMachine(void);


  // Global Variables
volatile char slow_input_down;
char display_line[4][11];
char *display[4];
// LCD text buffer has changed; foreground should transmit it at the scheduled update.
volatile unsigned char display_changed;
// B0 ISR request for a 200 ms foreground display refresh.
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

// Updated by the timer ISR; volatile makes foreground reads observe memory changes.
volatile unsigned int p6_ticks = 0;

// SW1 ISR posts this flag; main consumes it and calls the movement process.
// SW1 ISR-to-main event flag; main copies and clears it atomically.
volatile unsigned char start_requested = FALSE;
// SW2 ISR-to-main event flag for sensor calibration only.
volatile unsigned char action_requested = FALSE;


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

// Dac values
// Ramp-complete flag, not feedback proving the motor supply reached a measured voltage.
extern volatile unsigned char DAC_ready;


//void main(void){
// Initialize hardware once, then repeatedly service the nonblocking foreground tasks.
void main(void){
    unsigned char start;
    unsigned char action;
    unsigned int saved;

    WDTCTL = WDTPW | WDTHOLD;   // stop watchdog timer
    // Mask interrupts briefly so shared multi-part data cannot change halfway through this operation.
    __disable_interrupt();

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
    Init_Timer_B3();
    Motor_Init();
    Init_Timer_B1();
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
  // Starts the voltage ramp; movement.c waits for its completion flag.
  Init_DAC();
  Movement_Init();
  enable_interrupts();

  LCD_BACKLITE_DIMING = PERCENT_90;

//------------------------------------------------------------------------------
// Begining of the "While" Operating System
//------------------------------------------------------------------------------
  while (ALWAYS) {
      saved = __get_SR_register();
      // Mask interrupts briefly so shared multi-part data cannot change halfway through this operation.
      __disable_interrupt();
      start = start_requested;
      // Copy the ISR-posted button event before clearing its shared flag.
      action = action_requested;
      start_requested = FALSE;
      // Consume the event once so a single button press does not repeat on every main-loop pass.
      action_requested = FALSE;
      __bis_SR_register(saved & GIE);

      Movement_Process(start, action);     // Restore calibrated route and PD; the saved PWM test is no longer called.

      // Display refresh is slower than steering; do not tie movement updates to LCD refresh timing.
      if (update_display) {
          Motion_Display();
      }

      Display_Process();
  }
//------------------------------------------------------------------------------

}






