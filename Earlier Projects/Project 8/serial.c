    //------------------------------------------------------------------------------
// File Name: serial.c
// Description: Configures eUSCI_A0 (J9) and eUSCI_A1 (J14) for 8 MHz SMCLK
//              and 8N1. Provides foreground access to the A0 RX/TX buffers.
// Author: Camden Leibee
//------------------------------------------------------------------------------
#include "msp430.h"
#include "Include/serial.h"

// Lecture 13 values for 8 MHz SMCLK. MCTLW packs UCBRS, UCBRF and UCOS16.
// At 115,200 use 16x oversampling. At 460,800 use low-frequency mode.
#define UART_BRW_115200   (4)
#define UART_MCTLW_115200 (0x5551)
#define UART_BRW_460800   (17)
#define UART_MCTLW_460800 (0x4A00)

volatile unsigned char IOT_Ring_Rx[SERIAL_BUFFER_SIZE];
volatile unsigned int iot_rx_wr = 0;
volatile unsigned int iot_rx_rd = 0;
char iot_TX_buf[SERIAL_BUFFER_SIZE];
volatile unsigned int iot_tx = 0;

// Function: Init_Serial_UCA0
// Configure the J9 UART. Call at startup or with interrupts masked and A0 idle.
// Resetting the indices discards any bytes queued at the previous baud rate.
void Init_Serial_UCA0(char speed) {
    UCA0CTLW0 = UCSWRST;                   // Hold UART in reset during setup.
    UCA0CTLW0 |= UCSSEL__SMCLK;
    // Other CTLW0 bits stay zero: asynchronous UART, 8 data bits, no parity,
    // one stop bit, LSB first.
    UCA0CTLW1 = 0;
    UCA0IE = 0;
    UCA0STATW &= ~UCLISTEN;                // Use the external J9 pins.

    switch (speed) {
        case SERIAL_460800:
            UCA0BRW = UART_BRW_460800;
            UCA0MCTLW = UART_MCTLW_460800;
            break;
        case SERIAL_115200:
        default:
            UCA0BRW = UART_BRW_115200;
            UCA0MCTLW = UART_MCTLW_115200;
            break;
    }
    iot_rx_wr = 0;
    iot_rx_rd = 0;
    iot_tx = 0;
    UCA0CTLW0 &= ~UCSWRST;
    UCA0IE = UCRXIE;                       // RX always on. Enable TX only to send.
}

// Function: Init_Serial_UCA1
// Configure the J14 PC backchannel separately from the Project 8 J9 exchange.
void Init_Serial_UCA1(char speed) {
    UCA1CTLW0 = UCSWRST;
    UCA1CTLW0 |= UCSSEL__SMCLK;
    UCA1CTLW1 = 0;
    UCA1IE = 0;
    UCA1STATW &= ~UCLISTEN;

    switch (speed) {
        case SERIAL_460800:
            UCA1BRW = UART_BRW_460800;
            UCA1MCTLW = UART_MCTLW_460800;
            break;
        case SERIAL_115200:
        default:
            UCA1BRW = UART_BRW_115200;
            UCA1MCTLW = UART_MCTLW_115200;
            break;
    }
    UCA1CTLW0 &= ~UCSWRST;
    UCA1IE = UCRXIE;
}

// Function: UCA0_Serial_Busy
// TXIE indicates a queued message. UCBUSY includes bytes still being shifted
// on TX or sampled on RX. Both must be clear before changing the baud rate.
unsigned char UCA0_Serial_Busy(void) {
    return ((UCA0IE & UCTXIE) != 0) || ((UCA0STATW & UCBUSY) != 0);
}

// Function: UCA0_Transmit_Message
// Copy a nonempty, NUL-terminated message into the ISR's buffer. Return 1
// when queued or 0 if busy or the message will not fit.
unsigned char UCA0_Transmit_Message(const char *message) {
    unsigned int length = 0;
    unsigned int i;

    if (UCA0_Serial_Busy()) return 0;
    while (message[length] != '\0') {
        if (length >= SERIAL_BUFFER_SIZE - 1) return 0;
        length++;
    }
    if (length == 0) return 0;

    // Publish the complete message and reset the index before the ISR can run.
    for (i = 0; i <= length; i++) iot_TX_buf[i] = message[i];
    iot_tx = 0;
    UCA0IE |= UCTXIE;                      // TXIFG is already set when TXBUF is ready.
    return 1;
}

// Function: UCA0_Read_Character
// Remove one byte from the ring, returning 0 immediately if the ring is empty.
unsigned char UCA0_Read_Character(unsigned char *character) {
    if (iot_rx_rd == iot_rx_wr) return 0;
    *character = IOT_Ring_Rx[iot_rx_rd];
    if (++iot_rx_rd >= SERIAL_BUFFER_SIZE) iot_rx_rd = 0;
    return 1;
}
