//------------------------------------------------------------------------------
// File: drive.c
// Purpose: Own the motors, parser mode, course clock, and LCD throughout Project 10.
// Timer B1 stops outputs on the first 10 ms tick at or after the movement deadline.
//------------------------------------------------------------------------------
#include "msp430.h"                   // Protect shared timing state when starting and stopping a movement.
#include <string.h>                   // Prepare short foreground LCD status strings.
#include "Include/ports.h"            // Check the emitter output during a calibration stop.
#include "Include/macros.h"           // Use the existing PWM period and shared TRUE/FALSE values.
#include "Include/project_time.h"     // Read the existing millisecond clock.
#include "Include/motors.h"           // Reuse the polarity-interlocked low-level motor functions.
#include "Include/commands.h"         // Remove validated requests in FIFO order.
#include "Include/iot.h"              // Require configured Wi-Fi and restore its LCD display when idle.
#include "Include/drive_config.h"     // Keep calibration values separate from execution logic.
#include "Include/drive.h"
#include "Include/movement.h"         // Hand off the motors to the poster state machine.
#include "Include/functions.h"       // Control the LCD backlight without changing motor PWM.
#include "Include/sensors.h"          // Complete sensor calibration before accepting motion.

#if DRIVE_FORWARD_RIGHT_DUTY <= 0 || DRIVE_FORWARD_RIGHT_DUTY >= WHEEL_PERIOD || \
    DRIVE_FORWARD_LEFT_DUTY <= 0 || DRIVE_FORWARD_LEFT_DUTY >= WHEEL_PERIOD || \
    DRIVE_REVERSE_RIGHT_DUTY <= 0 || DRIVE_REVERSE_RIGHT_DUTY >= WHEEL_PERIOD || \
    DRIVE_REVERSE_LEFT_DUTY <= 0 || DRIVE_REVERSE_LEFT_DUTY >= WHEEL_PERIOD || \
    DRIVE_PIVOT_DUTY <= 0 || DRIVE_PIVOT_DUTY >= WHEEL_PERIOD
#error Drive calibration PWM values must be positive and below WHEEL_PERIOD.
#endif

extern volatile unsigned char DAC_ready; // Ramp completion is a commanded state, not a voltage measurement.
extern volatile unsigned char action_requested; // SW2 latch set by the debounced port ISR.
extern char display_line[4][11];
extern volatile unsigned char display_changed;

volatile unsigned char drive_state = DRIVE_WAIT_POWER;
volatile unsigned char drive_error = 0;
volatile unsigned char drive_direction = 0;
volatile unsigned int drive_duration_ms = 0;
volatile unsigned int drive_completed = 0;
static volatile unsigned long drive_started; // Main writes this atomically; Timer B1 reads it in the ISR.
static volatile unsigned char deadline_reached;
static unsigned long wait_started;    // Foreground-only power/settling deadline.
static DriveCommand current_command;  // Keep the popped request while stopped or running.

static unsigned char network_shown;      // Latch the first presentation of SSID and IP.
static unsigned long network_shown_at;   // Leave network information visible before the waiting screen.
static unsigned char arrived_pad;        // Zero means the car has left its last pad or has yet to arrive.
static unsigned char course_running;     // Start on the first accepted course command.
static unsigned long course_started;     // Origin for the displayed seconds counter.
static unsigned long course_finished;    // Freeze time when the exit drive physically stops.

static void Stop_And_Clear(void) {
    unsigned int saved = __get_SR_register();
    __disable_interrupt();
    Motor_Stop();                     // Cancel physical output before clearing software requests.
    if (Movement_Status() != POSTER_IDLE) Movement_Stop(); // Abort any autonomous phase and power down IR.
    else if (!Calibration_Ready() && (P2OUT & IR_LED)) Calibration_Start(project_ms); // Restart interrupted lit calibration.
    arrived_pad = 0;                  // A stop alone does not certify arrival at a pad.
    deadline_reached = FALSE;
    commands_stop_requested = FALSE; // A later fresh phone command may run; no SW2 press is needed.
    if (drive_state != DRIVE_FAULT) drive_state = DAC_ready ? DRIVE_IDLE : DRIVE_WAIT_POWER;
    __bis_SR_register(saved & GIE);
    commands_mode = COMMAND_MODE_LOCKED; // Reopen floor input only after the next readiness check.
    Commands_Clear_Queued();          // Discard old queued and partially assembled movements.
    LCD_Backlight_Set(TRUE);          // SW1 and TCP stop make the stationary display readable.
    if (drive_state != DRIVE_FAULT) IOT_Restore_Display(); // Preserve a motor/power fault instead of hiding it behind network rows.
}

static void Set_Fault(unsigned char reason) {
    Motor_Stop();                     // All fault exits immediately remove motor output.
    drive_state = DRIVE_FAULT;
    drive_error = reason;
    deadline_reached = FALSE;
    Commands_Clear_Queued();
    LCD_Backlight_Set(TRUE);          // Make a power or motor fault visible even between pads.
    strcpy(display_line[0], reason == DRIVE_ERROR_POWER ? "Power Err " : "Motor Err ");
    display_changed = TRUE;
}

void Drive_Init(void) {
    Motor_Stop();
    drive_state = DRIVE_WAIT_POWER;
    drive_error = 0;
    drive_direction = 0;
    drive_duration_ms = 0;
    drive_completed = 0;
    deadline_reached = FALSE;
    drive_started = 0;
    wait_started = Time_Now();         // Allow the DAC to ramp in parallel with calibration and Wi-Fi.
    Calibration_Start(wait_started);  // SW2 will collect ambient, white, then black measurements.
}

void Drive_Timer_Tick(void) {
    if (drive_state == DRIVE_RUNNING && !deadline_reached &&
        (commands_stop_requested || project_ms - drive_started >= drive_duration_ms)) {
        Motor_Stop();                 // Stop in the timer ISR even if foreground LCD work is in progress.
        deadline_reached = TRUE;      // Leave queue and display handling to the main loop.
    }
}

// Read and clear the SW2 event atomically so a foreground pass cannot lose a fresh press.
static unsigned char Take_Calibration_Press(void) {
    unsigned int saved = __get_SR_register();
    unsigned char pressed;
    __disable_interrupt();
    pressed = action_requested;
    action_requested = FALSE;
    __bis_SR_register(saved & GIE);
    return pressed;
}

// Process one autonomous step without masking UART interrupts during PD arithmetic.
static void Process_Poster(unsigned long now) {
    Poster_State previous = Movement_Status();
    if (!commands_stop_requested) {
        if (previous == POSTER_CIRCLE && Commands_Read(&current_command)) {
            if (Movement_Exit(now, current_command.direction == 'X')) {
                commands_mode = COMMAND_MODE_LOCKED; // One exit request is enough.
                Commands_Clear_Queued();             // Drop duplicate exit requests.
            }
        }
        Movement_Process(now);                       // Run one nonblocking route step.
    }
    if (Movement_Status() == POSTER_EXIT_PAUSE && previous != POSTER_EXIT_PAUSE)
        course_finished = now;                       // Exclude the final inspection pause from elapsed time.
    if (Movement_Status() == POSTER_ERROR) drive_state = DRIVE_IDLE; // Another attempt can be started after a fault.
    commands_mode = Movement_Status() == POSTER_CIRCLE ? COMMAND_MODE_EXIT : COMMAND_MODE_LOCKED;
}

void Drive_Process(void) {
    unsigned long now = Time_Now();
    unsigned int saved;
    unsigned char started = FALSE;
    unsigned char calibration_press = Take_Calibration_Press();

    if (commands_stop_requested) {
        Stop_And_Clear();                 // Prioritize network stop, SW1, and transport failures.
        return;
    }
    if (!Calibration_Ready()) Calibration_Process(now, calibration_press); // Keep the startup UI responsive during the DAC ramp.
    if (drive_state == DRIVE_FAULT) return;
    if (drive_state == DRIVE_WAIT_POWER) {
        if (DAC_ready) drive_state = DRIVE_IDLE;
        else if (now - wait_started >= DRIVE_POWER_TIMEOUT_MS) Set_Fault(DRIVE_ERROR_POWER);
        return;
    }
    if (!IOT_Ready()) {
        if (drive_state == DRIVE_RUNNING || drive_state == DRIVE_SETTLING || drive_state == DRIVE_POSTER)
            Stop_And_Clear();             // Stop active wheel commands if the Wi-Fi setup is lost.
        commands_mode = COMMAND_MODE_LOCKED;
        return;
    }
    if (!Calibration_Ready()) return;     // Do not accept any floor drive until all three captures pass.
    if (!network_shown) {
        IOT_Restore_Display();            // Show SSID and IP after the final calibration prompt.
        network_shown_at = now;
        network_shown = TRUE;
    }
    if (now - network_shown_at < DRIVE_NETWORK_SHOW_MS) return;
    if (drive_state == DRIVE_POSTER) {
        Process_Poster(now);              // Floor and poster phases never both command the wheels.
        return;
    }
    commands_mode = COMMAND_MODE_FLOOR;
    if (commands_handoff_pending)
        LCD_Backlight_Set(TRUE);      // Show BL Start from the accepted Mat 8 batch through the poster finish.
    if (!course_running && commands_queued) {
        course_started = now;             // Start before a timed move's settling interval.
        course_running = TRUE;
    }
    if (drive_state == DRIVE_RUNNING) {
        if (deadline_reached) {
            drive_completed++;
            deadline_reached = FALSE;
            drive_state = DRIVE_IDLE;
        }
        return;
    }
    if (drive_state == DRIVE_IDLE) {
        if (!Commands_Read(&current_command)) return;
        if (Movement_Status() == POSTER_ERROR) Movement_Stop(); // Clear the previous attempt's error on fresh input.
        if (current_command.direction == 'P') {
            arrived_pad = (unsigned char)current_command.duration_ms; // Report pad arrival only after prior moves have stopped.
            LCD_Backlight_Set(TRUE);  // Give the TA a lit Arrived 0X display until the next departure.
            return;
        }
        arrived_pad = 0;                  // Clear the arrival label as soon as the next move is selected.
        LCD_Backlight_Set(commands_handoff_pending); // Dark on the floor, lit during the Mat 8 preset.
        Motor_Stop();
        wait_started = now;
        drive_state = DRIVE_SETTLING;
        return;
    }
    if (now - wait_started < DRIVE_SETTLE_MS) return; // Honor the H-bridge reversal interlock.

    saved = __get_SR_register();
    __disable_interrupt();               // Keep SW1 from interrupting between the stop check and motor startup.
    if (commands_stop_requested) {
        __bis_SR_register(saved & GIE);
        return;
    }
    switch (current_command.direction) {
        case 'F': started = Motor_Forward(DRIVE_FORWARD_RIGHT_DUTY, DRIVE_FORWARD_LEFT_DUTY); break;
        case 'B': started = Motor_Backward(DRIVE_REVERSE_RIGHT_DUTY, DRIVE_REVERSE_LEFT_DUTY); break;
        case 'L': started = Motor_Counterclockwise(DRIVE_PIVOT_DUTY); break;
        case 'R': started = Motor_Clockwise(DRIVE_PIVOT_DUTY); break;
        case 'A':
        case 'C':
            if (Movement_Start(now, current_command.duration_ms, current_command.direction == 'A')) {
                drive_state = DRIVE_POSTER;
                commands_mode = COMMAND_MODE_LOCKED;
                Commands_Clear_Queued(); // Prevent later Wi-Fi batches from leaking into autonomous operation.
                __bis_SR_register(saved & GIE);
                return;
            }
            break;
        default: break;
    }
    if (started) {
        drive_direction = current_command.direction;
        drive_duration_ms = current_command.duration_ms;
        drive_started = project_ms;       // Start timing only after the hardware accepts motor output.
        deadline_reached = FALSE;
        drive_state = DRIVE_RUNNING;
    }
    __bis_SR_register(saved & GIE);
    if (!started) Set_Fault(DRIVE_ERROR_MOTOR);
}

// Map the Project 7 capture states to the ten-character boot prompts.
static const char *Calibration_Label(void) {
    switch (Calibration_Status()) {
        case CAL_AMBIENT_WAIT: return "AMB: SW2  ";
        case CAL_WHITE_WAIT: return "WHITE: SW2";
        case CAL_BLACK_WAIT: return "BLACK: SW2";
        case CAL_ERROR: return "CAL ERR S2";
        case CAL_LIGHT_SETTLE: return "IR SETTLE ";
        default: return "SAMPLING  ";
    }
}

static void Write_Digits(char *field, unsigned int value, unsigned char width) {
    while (width) {
        field[--width] = '0' + value % 10U; // Fill right to left without pulling in formatted I/O.
        value /= 10U;
    }
}

// Keep the four LCD rows in the layout appropriate to calibration, Wi-Fi, or the course.
void Drive_Draw_Display(void) {
    unsigned long now = Time_Now();
    unsigned long seconds;
    Poster_State poster = Movement_Status();

    if (drive_state == DRIVE_FAULT) return; // Leave the existing drive fault visible.
    if (!Calibration_Ready()) {
        strcpy(display_line[0], Calibration_Label());
        strcpy(display_line[1], "          ");
        strcpy(display_line[2], "          ");
        strcpy(display_line[3], "          ");
    } else {
        if (!IOT_Ready()) {
            IOT_Show_Setup_Status();      // The calibration prompt no longer owns the screen.
            return;
        }
        if (!network_shown || now - network_shown_at < DRIVE_NETWORK_SHOW_MS) return;
        if (!course_running) {
            IOT_Restore_Display();        // Place the IP below the two waiting prompt rows.
            strcpy(display_line[0], " Waiting  ");
            strcpy(display_line[1], "for input ");
        } else {
            IOT_Show_Course_IP();         // Keep the cached address in the middle during the run.
            seconds = ((poster == POSTER_DONE || poster == POSTER_EXIT_PAUSE ? course_finished : now)
                        - course_started) / 1000UL;
            if (seconds > 999UL) seconds = 999UL; // Fit the handout's three-digit field.
            if (poster == POSTER_DONE) {
                strcpy(display_line[0], Movement_Label());
                strcpy(display_line[1], " Course   ");
                strcpy(display_line[2], " Complete ");
                strcpy(display_line[3], "Time: 000s");
            } else {
                strcpy(display_line[0], (poster != POSTER_IDLE || commands_handoff_pending) ? Movement_Label() :
                                       (arrived_pad ? "Arrived 00" : "          "));
                if (arrived_pad && poster == POSTER_IDLE && !commands_handoff_pending)
                    display_line[0][9] = '0' + arrived_pad; // Fill only the arrival template's final digit.
                strcpy(display_line[3], "      000s");
                display_line[3][0] = command_last_accepted.direction; // Show the latest accepted operation, without its PIN.
                Write_Digits(&display_line[3][1], command_last_accepted.duration_ms, 4);
            }
            Write_Digits(&display_line[3][6], (unsigned int)seconds, 3);
        }
    }
    display_changed = TRUE;
}
