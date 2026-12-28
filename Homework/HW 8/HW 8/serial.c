//------------------------------------------------------------------------------
// File Name: serial.c
// Description: Configures both UARTs for 8 MHz SMCLK, 8N1, and LSB first.
//              Queues A1 messages for the transmit-ready interrupt.
// Author: Camden Leibee
// Date: October 30, 2026
//------------------------------------------------------------------------------
#include "msp430.h"
#include "Include/serial.h"

volatile unsigned char USB_Ring_Rx[SERIAL_BUFFER_SIZE];
volatile unsigned int usb_rx_wr = 0;
volatile unsigned int usb_rx_rd = 0;
char usb_TX_buf[SERIAL_BUFFER_SIZE];
volatile unsigned int usb_tx = 0;

// BRCLK   Baud      UCOS16  UCBRx  UCBRFx  UCBRSx
// 8000000 115200       1       4       5     0x55
// 8000000 460800       0      17       0     0x4A
void Init_Serial_UCA0(char speed) {
    UCA0CTLW0 = UCSWRST;                   // Configure while held in reset.
    UCA0CTLW0 |= UCSSEL__SMCLK;
    // Other CTLW0 bits stay zero: UART, 8 bits, no parity, 1 stop, LSB first.
    UCA0CTLW1 = 0;
    UCA0IE = 0;
    UCA0STATW &= ~UCLISTEN;                // Physical pins, not internal loopback.

    switch (speed) {
        case SERIAL_460800:
            UCA0BRW = 17;
            UCA0MCTLW = 0x4A00;
            break;
        case SERIAL_115200:
        default:
            UCA0BRW = 4;
            UCA0MCTLW = 0x5551;
            break;
    }
    UCA0CTLW0 &= ~UCSWRST;
    UCA0IE = UCRXIE;
}

void Init_Serial_UCA1(char speed) {
    UCA1CTLW0 = UCSWRST;
    UCA1CTLW0 |= UCSSEL__SMCLK;
    UCA1CTLW1 = 0;
    UCA1IE = 0;
    UCA1STATW &= ~UCLISTEN;

    switch (speed) {
        case SERIAL_460800:
            UCA1BRW = 17;
            UCA1MCTLW = 0x4A00;
            break;
        case SERIAL_115200:
        default:
            UCA1BRW = 4;
            UCA1MCTLW = 0x5551;
            break;
    }
    usb_rx_wr = 0;
    usb_rx_rd = 0;
    usb_tx = 0;
    UCA1CTLW0 &= ~UCSWRST;
    UCA1IE = UCRXIE;
    // Releasing reset sets TXIFG. No startup NUL byte is needed to start TX.
}

unsigned char UCA1_Transmit_Busy(void) {
    // TXIE covers queued bytes; UCBUSY also covers the last byte on the wire.
    return ((UCA1IE & UCTXIE) != 0) || ((UCA1STATW & UCBUSY) != 0);
}

unsigned char UCA1_Transmit_Message(const char *message) {
    unsigned int length = 0;
    unsigned int i;

    if (UCA1_Transmit_Busy()) return 0;
    while (message[length] != '\0') {
        if (length >= SERIAL_BUFFER_SIZE - 1) return 0;
        length++;
    }
    if (length == 0) return 0;

    for (i = 0; i <= length; i++) usb_TX_buf[i] = message[i];
    usb_tx = 0;
    UCA1IE |= UCTXIE;                      // TXIFG requests the first TX interrupt.
    return 1;
}

unsigned char UCA1_Read_Character(unsigned char *character) {
    if (usb_rx_rd == usb_rx_wr) return 0;
    *character = USB_Ring_Rx[usb_rx_rd];
    if (++usb_rx_rd >= SERIAL_BUFFER_SIZE) usb_rx_rd = 0;
    return 1;
}
