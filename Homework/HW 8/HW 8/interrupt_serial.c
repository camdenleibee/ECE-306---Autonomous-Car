//------------------------------------------------------------------------------
// File Name: interrupt_serial.c
// Description: Captures received characters and services buffered A1 transmit.
//              ISRs never wait for a UART or update the LCD.
// Author: Camden Leibee
// Date: October 30, 2026
//------------------------------------------------------------------------------
#include "msp430.h"
#include "Include/serial.h"

volatile unsigned char uca0_rx_test = 0;
volatile unsigned char uca1_rx_test = 0;

#pragma vector = EUSCI_A0_VECTOR
__interrupt void eUSCI_A0_ISR(void) {
    switch (__even_in_range(UCA0IV, 0x08)) {
        case 0:
            break;
        case 2:                           // A0 RX: retained for port testing.
            uca0_rx_test = UCA0RXBUF;
            break;
        case 4:
            UCA0IE &= ~UCTXIE;             // HW8's message is sent through A1.
            break;
        default:
            break;
    }
}

#pragma vector = EUSCI_A1_VECTOR
__interrupt void eUSCI_A1_ISR(void) {
    unsigned int next;

    switch (__even_in_range(UCA1IV, 0x08)) {
        case 0:
            break;
        case 2:                           // RXIFG: read RXBUF exactly once.
            uca1_rx_test = UCA1RXBUF;
            next = usb_rx_wr + 1;
            if (next >= SERIAL_BUFFER_SIZE) next = 0;
            if (next != usb_rx_rd) {       // Full ring: discard this new byte.
                USB_Ring_Rx[usb_rx_wr] = uca1_rx_test;
                usb_rx_wr = next;         // Publish after storing the character.
            }
            break;
        case 4:                           // TXIFG guarantees TXBUF can accept a byte.
            if (usb_tx < SERIAL_BUFFER_SIZE && usb_TX_buf[usb_tx] != '\0') {
                UCA1TXBUF = usb_TX_buf[usb_tx++];
            }
            if (usb_tx >= SERIAL_BUFFER_SIZE || usb_TX_buf[usb_tx] == '\0') {
                UCA1IE &= ~UCTXIE;         // End of message; do not transmit the NUL.
                usb_tx = 0;
            }
            break;
        default:
            break;
    }
}
