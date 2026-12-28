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
            if (next >= IOT_RX_RING_SIZE) next = 0;
            if (next != iot_rx_rd) {       // Preserve unread bytes if the ring is full.
                IOT_Ring_Rx[iot_rx_wr] = uca0_rx_test;
                iot_rx_wr = next;         // Publish only after the byte is stored.
            } else {
                iot_rx_dropped++;         // Make dropped bytes visible rather than silently corrupting a frame.
                iot_rx_fault = 1;         // Ask foreground code to stop trusting this input stream.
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
#pragma vector = EUSCI_A1_VECTOR           // Associate this function with UCA1's interrupt vector.
__interrupt void eUSCI_A1_ISR(void) {      // Handle PC UART receive and transmit events.
    unsigned int next;                    // Calculate the next queue position before committing a write.

    switch (__even_in_range(UCA1IV, UCIV__UCTXCPTIFG)) { // Identify and acknowledge the interrupt source.
        case UCIV__UCRXIFG:                    // Handle a character received from the PC.
            uca1_rx_test = UCA1RXBUF;          // Read the hardware receive buffer exactly once.
            pc_ready = 1;                     // Permit future PC transmissions after this first received character.

            next = usb_rx_wr + 1;             // Calculate the next write position before changing the ring.
            if (next >= SERIAL_BUFFER_SIZE) { // Check whether that position reaches the end of the array.
                next = 0;                     // Wrap the next position back to the beginning.
            }

            if (next != usb_rx_rd) {          // Preserve unread characters by checking that the ring is not full.
                USB_Ring_Rx[usb_rx_wr] = uca1_rx_test; // Store the newly received character.
                usb_rx_wr = next;             // Publish the updated position after the character is stored.
            }
            break;

        case UCIV__UCTXIFG:                // The UART transmit buffer can accept another character.
            if (pc_ready && pc_tx_rd != pc_tx_wr) { // Require PC readiness and a nonempty queue.
                UCA1TXBUF = pc_tx_buffer[pc_tx_rd]; // Hand one queued character to the UART hardware.
                pc_tx_rd++;               // Advance past the character handed to the UART.
                if (pc_tx_rd >= SERIAL_BUFFER_SIZE) { // Check whether the read index reached the end.
                    pc_tx_rd = 0;         // Wrap the read index back to the beginning.
                }
            }

            if (!pc_ready || pc_tx_rd == pc_tx_wr) { // Stop servicing TX when no allowed work remains.
                UCA1IE &= ~UCTXIE;         // Disable TX interrupts to avoid repeatedly interrupting on an empty queue.
            }
            break;                        // Finish handling this transmit event.

        default:                          // Handle any other enabled UCA1 interrupt source.
            break;                        // No additional action is needed for this test.
    }
}
