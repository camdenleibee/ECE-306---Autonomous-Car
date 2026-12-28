//------------------------------------------------------------------------------
// File Name: interrupt_serial.c
// Description: Moves A0/J9 bytes between the UART registers and RAM buffers.
//              LCD updates, command assembly and button actions run in main.
// Author: Camden Leibee
//------------------------------------------------------------------------------
#include "msp430.h"
#include "Include/serial.h"

volatile unsigned char uca0_rx_test = 0;
volatile unsigned char uca1_rx_test = 0;

// Function: eUSCI_A0_ISR
// RXIFG reads one J9 byte into the ring. TXIFG feeds one queued byte to J9.
#pragma vector = EUSCI_A0_VECTOR
__interrupt void eUSCI_A0_ISR(void) {
    unsigned int next;

    switch (__even_in_range(UCA0IV, UCIV__UCTXCPTIFG)) {
        case UCIV__UCRXIFG:
            uca0_rx_test = UCA0RXBUF;      // Reading RXBUF acknowledges RXIFG.
            next = iot_rx_wr + 1;
            if (next >= SERIAL_BUFFER_SIZE) next = 0;
            if (next != iot_rx_rd) {       // Preserve unread bytes if the ring is full.
                IOT_Ring_Rx[iot_rx_wr] = uca0_rx_test;
                iot_rx_wr = next;         // Publish only after the byte is stored.
            }
            break;

        case UCIV__UCTXIFG:
            // TXIFG means TXBUF can accept one byte. The foreground enabled
            // this interrupt with a nonempty message and a terminating NUL.
            UCA0TXBUF = iot_TX_buf[iot_tx++];
            if (iot_TX_buf[iot_tx] == '\0') {
                UCA0IE &= ~UCTXIE;         // The NUL stays in RAM.
                iot_tx = 0;               // The UART shifts out the last byte itself.
            }
            break;

        default:
            break;
    }
}

// Function: eUSCI_A1_ISR
// Capture J14/PC backchannel test traffic separately from J9 commands.
#pragma vector = EUSCI_A1_VECTOR
__interrupt void eUSCI_A1_ISR(void) {
    switch (__even_in_range(UCA1IV, UCIV__UCTXCPTIFG)) {
        case UCIV__UCRXIFG:
            uca1_rx_test = UCA1RXBUF;
            break;
        default:
            break;
    }
}
