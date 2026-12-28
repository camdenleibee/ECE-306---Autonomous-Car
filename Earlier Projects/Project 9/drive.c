//------------------------------------------------------------------------------
// File: drive.c
// Purpose: Execute validated FIFO movements without blocking UART/Wi-Fi processing.
// Timer B1 stops outputs on the first 10 ms tick at or after the movement deadline.
//------------------------------------------------------------------------------
#include "msp430.h"                   // Protect shared timing state when starting and stopping a movement.
#include <string.h>                   // Prepare short foreground LCD status strings.
#include "Include/macros.h"           // Use the existing PWM period and shared TRUE/FALSE values.
#include "Include/project_time.h"     // Read the existing millisecond clock.
#include "Include/motors.h"           // Reuse the polarity-interlocked low-level motor functions.
#include "Include/commands.h"         // Remove validated requests in FIFO order.
#include "Include/iot.h"              // Require configured Wi-Fi and restore its LCD display when idle.
#include "Include/drive_config.h"     // Keep calibration values separate from execution logic.
#include "Include/drive.h"

#if DRIVE_FORWARD_RIGHT_DUTY <= 0 || DRIVE_FORWARD_RIGHT_DUTY >= WHEEL_PERIOD || \
    DRIVE_FORWARD_LEFT_DUTY <= 0 || DRIVE_FORWARD_LEFT_DUTY >= WHEEL_PERIOD || \
    DRIVE_REVERSE_RIGHT_DUTY <= 0 || DRIVE_REVERSE_RIGHT_DUTY >= WHEEL_PERIOD || \
    DRIVE_REVERSE_LEFT_DUTY <= 0 || DRIVE_REVERSE_LEFT_DUTY >= WHEEL_PERIOD || \
    DRIVE_PIVOT_DUTY <= 0 || DRIVE_PIVOT_DUTY >= WHEEL_PERIOD
#error Drive calibration PWM values must be positive and below WHEEL_PERIOD.
#endif

extern volatile unsigned char DAC_ready; // Ramp completion is a commanded state, not a voltage measurement.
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

static void Show_Direction(void) {
    const char *label;
    switch (current_command.direction) {
        case 'F': label = " Forward  "; break;
        case 'B': label = " Backward "; break;
        case 'L': label = "Spin Left "; break;
        default: label = "Spin Right"; break;
    }
    strcpy(display_line[0], label);    // Show movement intent while preserving the displayed network address below.
    display_changed = TRUE;
}

static void Stop_And_Clear(void) {
    unsigned int saved = __get_SR_register();
    __disable_interrupt();
    Motor_Stop();                     // Cancel physical output before clearing software requests.
    deadline_reached = FALSE;
    commands_stop_requested = FALSE; // A later fresh phone command may run; no SW2 press is needed.
    if (drive_state != DRIVE_FAULT) drive_state = DAC_ready ? DRIVE_IDLE : DRIVE_WAIT_POWER;
    __bis_SR_register(saved & GIE);
    Commands_Clear_Queued();          // Discard old queued and partially assembled movements.
    if (drive_state != DRIVE_FAULT) IOT_Restore_Display(); // Preserve a motor/power fault instead of hiding it behind network rows.
}

static void Set_Fault(unsigned char reason) {
    Motor_Stop();                     // All fault exits immediately remove motor output.
    drive_state = DRIVE_FAULT;
    drive_error = reason;
    deadline_reached = FALSE;
    Commands_Clear_Queued();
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
    wait_started = Time_Now();         // Wait for the retained DAC ramp without occupying the CPU.
}

void Drive_Timer_Tick(void) {
    if (drive_state == DRIVE_RUNNING && !deadline_reached &&
        (commands_stop_requested || project_ms - drive_started >= drive_duration_ms)) {
        Motor_Stop();                 // Stop in the timer ISR even if foreground LCD work is in progress.
        deadline_reached = TRUE;      // Leave queue and display handling to the main loop.
    }
}

void Drive_Process(void) {
    unsigned long now = Time_Now();
    unsigned int saved;
    unsigned char started = FALSE;

    if (commands_stop_requested) {
        Stop_And_Clear();             // A network stop, SW1, or link/framing failure takes priority over the queue.
        return;
    }
    if (drive_state == DRIVE_FAULT) return; // A hardware-command fault requires a fresh startup.
    if (drive_state == DRIVE_WAIT_POWER) {
        if (DAC_ready) drive_state = DRIVE_IDLE;
        else if (now - wait_started >= DRIVE_POWER_TIMEOUT_MS) Set_Fault(DRIVE_ERROR_POWER);
        return;
    }
    if (!IOT_Ready()) {
        if (drive_state == DRIVE_RUNNING || drive_state == DRIVE_SETTLING) Stop_And_Clear();
        return;                       // Never begin a new movement without configured Wi-Fi.
    }
    if (drive_state == DRIVE_RUNNING) {
        if (deadline_reached) {
            drive_completed++;       // This request completed its timed interval.
            deadline_reached = FALSE;
            drive_state = DRIVE_IDLE;
            IOT_Restore_Display();
        }
        return;
    }
    if (drive_state == DRIVE_IDLE) {
        if (Commands_Read(&current_command)) {
            Motor_Stop();             // Stop before every request, including polarity-changing pivots.
            wait_started = Time_Now();
            drive_state = DRIVE_SETTLING;
        }
        return;
    }
    if (now - wait_started < DRIVE_SETTLE_MS) return; // Retry later without a delay loop.

    saved = __get_SR_register();
    __disable_interrupt();           // Prevent SW1 from stopping between the final check and motor startup.
    if (commands_stop_requested) {
        __bis_SR_register(saved & GIE);
        return;
    }
    switch (current_command.direction) {
        case 'F': started = Motor_Forward(DRIVE_FORWARD_RIGHT_DUTY, DRIVE_FORWARD_LEFT_DUTY); break;
        case 'B': started = Motor_Backward(DRIVE_REVERSE_RIGHT_DUTY, DRIVE_REVERSE_LEFT_DUTY); break;
        case 'L': started = Motor_Counterclockwise(DRIVE_PIVOT_DUTY); break;
        case 'R': started = Motor_Clockwise(DRIVE_PIVOT_DUTY); break;
        default: break;
    }
    if (started) {
        drive_direction = current_command.direction;
        drive_duration_ms = current_command.duration_ms;
        drive_started = project_ms;   // Start timing only after motor output was accepted.
        deadline_reached = FALSE;
        drive_state = DRIVE_RUNNING; // Publish the complete timing state before the timer ISR can see it.
    }
    __bis_SR_register(saved & GIE);
    if (started) Show_Direction();
    else Set_Fault(DRIVE_ERROR_MOTOR);
}
