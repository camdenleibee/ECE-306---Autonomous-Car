//------------------------------------------------------------------------------
// File Name: serial_state_machine.c
// Description: Assembles Project 8 commands from J9, handles SW1/SW2, and
//              prepares LCD rows in the foreground.
// Author: Camden Leibee
//------------------------------------------------------------------------------
#include "msp430.h"
#include <string.h>
#include "Include/macros.h"
#include "Include/project_time.h"
#include "Include/serial.h"

#define LCD_STATUS_ROW  (0)                // LCD line 1
#define LCD_TX_ROW      (1)                // LCD line 2
#define LCD_BAUD_ROW    (2)                // LCD line 3
#define LCD_RX_ROW      (3)                // LCD line 4
#define COMMAND_LENGTH (10)                // Ten printable characters per command.
#define TX_STATUS_MS (1000UL)              // Let the user see the short UART reply.

#define SERIAL_WAITING  (0)
#define SERIAL_RECEIVED (1)
#define SERIAL_TRANSMIT (2)

extern char display_line[4][11];
extern volatile unsigned char display_changed;
extern volatile unsigned char update_display;
extern volatile unsigned char start_requested;
extern volatile unsigned char action_requested;

static const char blank_row[] = "          ";
static char speed;
static unsigned char state;
static unsigned long transmit_started;

// Keep a partial input line separate from the last complete command. New
// bytes can arrive without changing the command SW1 is about to return.
static char receive_line[COMMAND_LENGTH + 1];
static unsigned char receive_length;
static unsigned char discard_line;
static char command[COMMAND_LENGTH + 1];

// Function: Show_Baud
// Put the selected rate on line 3, padding the row to erase old characters.
static void Show_Baud(void) {
    strcpy(display_line[LCD_BAUD_ROW],
           speed == SERIAL_115200 ? " 115,200  " : " 460,800  ");
    display_changed = TRUE;
}

// Function: Process_Received_Character
// WaveForms appends CR/LF. A line ending commits only a complete ten-character
// command. The second character of CR/LF sees an empty line and is ignored.
static void Process_Received_Character(unsigned char received) {
    if (received == '\r' || received == '\n') {
        if (!discard_line && receive_length == COMMAND_LENGTH) {
            receive_line[COMMAND_LENGTH] = '\0';
            strcpy(command, receive_line);
            strcpy(display_line[LCD_RX_ROW], command);
            strcpy(display_line[LCD_STATUS_ROW], " Received ");
            state = SERIAL_RECEIVED;
            display_changed = TRUE;
        }
        receive_length = 0;
        discard_line = FALSE;
    } else if (received < ' ' || received > '~' || receive_length >= COMMAND_LENGTH) {
        // Reject an invalid or long line through its next terminator. Its
        // first ten characters must not become a valid command by themselves.
        discard_line = TRUE;
    } else if (!discard_line) {
        receive_line[receive_length++] = (char)received;
    }
}

// Function: Serial_App_Init
// Start J9 at the rate shown in the WaveForms example and display Waiting.
void Serial_App_Init(void) {
    speed = SERIAL_115200;
    Init_Serial_UCA0(speed);
    state = SERIAL_WAITING;
    receive_length = 0;
    discard_line = FALSE;

    strcpy(display_line[LCD_STATUS_ROW], " Waiting  ");
    strcpy(display_line[LCD_TX_ROW], blank_row);
    strcpy(display_line[LCD_RX_ROW], blank_row);
    Show_Baud();
    update_display = TRUE;                // Send the initial rows on the first pass.
}

// Function: Serial_NonBlocking
// Drain the RX ring, act on debounced button events, and update LCD text.
// Called on every main-loop pass. No baud, LCD, or transmit delay blocks main.
void Serial_NonBlocking(void) {
    unsigned int saved;
    unsigned char sw1;
    unsigned char sw2;
    unsigned char received;
    char reply[COMMAND_LENGTH + sizeof("\r\n")];

    while (UCA0_Read_Character(&received)) {
        Process_Received_Character(received);
    }

    // A reply takes much less than one LCD refresh. Keep Transmit visible
    // briefly while continuing to receive. A fresh command replaces it at once.
    if (state == SERIAL_TRANSMIT && Time_Now() - transmit_started >= TX_STATUS_MS) {
        strcpy(display_line[LCD_STATUS_ROW], " Waiting  ");
        state = SERIAL_WAITING;
        display_changed = TRUE;
    }

    // Snapshot the button flags with interrupts masked so a port ISR cannot
    // post an event between reading and clearing its flag. Leave events
    // pending until the current UART activity and any queued RX bytes finish.
    saved = __get_SR_register();
    __disable_interrupt();
    if (UCA0_Serial_Busy() || iot_rx_rd != iot_rx_wr) {
        __bis_SR_register(saved & GIE);
        return;
    }

    sw1 = start_requested;
    sw2 = action_requested;
    start_requested = FALSE;
    action_requested = FALSE;

    if (sw2) {
        // If both buttons are pending, apply the baud change only. Preserve
        // a complete command, but discard a partial line from the old rate.
        speed = (speed == SERIAL_115200) ? SERIAL_460800 : SERIAL_115200;
        Init_Serial_UCA0(speed);
        receive_length = 0;
        discard_line = FALSE;
    }
    __bis_SR_register(saved & GIE);

    if (sw2) {
        Show_Baud();
    } else if (sw1 && state == SERIAL_RECEIVED) {
        // The command stays ten characters on the LCD. Only the wire reply
        // gets CR/LF, so separate replies appear on separate WaveForms lines.
        strcpy(reply, command);
        strcpy(&reply[COMMAND_LENGTH], "\r\n");
        if (UCA0_Transmit_Message(reply)) {
            strcpy(display_line[LCD_STATUS_ROW], " Transmit ");
            strcpy(display_line[LCD_TX_ROW], command);
            strcpy(display_line[LCD_RX_ROW], blank_row);
            transmit_started = Time_Now();
            state = SERIAL_TRANSMIT;
            display_changed = TRUE;
        } else {
            // A new RX byte can start after interrupts were restored. Retain
            // the SW1 request so the foreground can retry when A0 is idle.
            start_requested = TRUE;
        }
    }
}
