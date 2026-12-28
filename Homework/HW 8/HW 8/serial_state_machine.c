//------------------------------------------------------------------------------
// File Name: serial_state_machine.c
// Description: Five-second splash, button baud selection, two-second send delay,
//              and display of characters actually received through UART A1.
// Author: Camden Leibee
// Date: October 30, 2026
//------------------------------------------------------------------------------
#include "msp430.h"
#include <string.h>
#include "Include/macros.h"
#include "Include/project_time.h"
#include "Include/serial.h"

#define HW8_SPLASH       (0)
#define HW8_READY        (1)
#define HW8_WAIT_TO_SEND (2)
#define HW8_SPLASH_MS    (5000UL)
#define HW8_SEND_WAIT_MS (2000UL)
#define LCD_ROW_WIDTH   (10)

extern char display_line[4][11];
extern volatile unsigned char display_changed;
extern volatile unsigned char update_display;
extern volatile unsigned char start_requested;
extern volatile unsigned char action_requested;

static const char message[] = "NCSU  #1";  // Two spaces between U and #.
static const char baud_115200[] = "115,200";
static const char baud_460800[] = "460,800";
static unsigned char state;
static unsigned char lcd_index;
static unsigned long state_started;

static void Show_Baud(char speed) {
    strcpy(display_line[0], "          ");
    strcpy(display_line[1], "          ");
    strcpy(display_line[2], "   Baud   ");
    strcpy(display_line[3], "          ");
    memcpy(&display_line[3][1],
           speed == SERIAL_115200 ? baud_115200 : baud_460800, 7);
    lcd_index = 0;
    display_changed = TRUE;
}

void Serial_App_Init(void) {
    strcpy(display_line[0], "   NCSU   ");
    strcpy(display_line[1], " WOLFPACK ");
    strcpy(display_line[2], "  ECE306  ");
    strcpy(display_line[3], "   HW 8   ");
    display_changed = TRUE;
    update_display = TRUE;                 // Show the splash on the first main pass.
    lcd_index = 0;
    state = HW8_SPLASH;
    state_started = Time_Now();
}

void Serial_NonBlocking(void) {
    unsigned long now = Time_Now();
    unsigned int saved;
    unsigned char sw1;
    unsigned char sw2;
    unsigned char received;
    char speed;

    if (state == HW8_SPLASH) {
        if (now - state_started < HW8_SPLASH_MS) return;
        Show_Baud(SERIAL_460800);
        state = HW8_READY;
    }

    // Finish any byte already on the wire before a button can change its baud.
    if (UCA1_Transmit_Busy()) return;

    saved = __get_SR_register();
    __disable_interrupt();
    sw1 = start_requested;
    sw2 = action_requested;
    start_requested = FALSE;
    action_requested = FALSE;
    __bis_SR_register(saved & GIE);

    if (sw1 || sw2) {
        speed = sw1 ? SERIAL_115200 : SERIAL_460800;
        saved = __get_SR_register();
        __disable_interrupt();
        Init_Serial_UCA0(speed);
        Init_Serial_UCA1(speed);           // Discard the previous receive queue.
        __bis_SR_register(saved & GIE);
        Show_Baud(speed);
        state_started = Time_Now();
        state = HW8_WAIT_TO_SEND;          // Another press restarts this delay.
        return;
    }

    while (UCA1_Read_Character(&received)) {
        if (received >= ' ' && received <= '~' && lcd_index < LCD_ROW_WIDTH) {
            display_line[0][lcd_index++] = (char)received;
            display_changed = TRUE;
        }
    }

    if (state == HW8_WAIT_TO_SEND && now - state_started >= HW8_SEND_WAIT_MS) {
        if (UCA1_Transmit_Message(message)) state = HW8_READY;
    }
}
