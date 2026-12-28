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

volatile unsigned char IOT_Ring_Rx[IOT_RX_RING_SIZE]; // Separate burst capacity from PC-side buffer sizes.
volatile unsigned int iot_rx_dropped = 0; // Retain overflow diagnostics for inspection in CCS.
volatile unsigned char iot_rx_fault = 0; // Foreground processing handles the fault outside the ISR.
volatile unsigned int iot_rx_wr = 0;
volatile unsigned int iot_rx_rd = 0;

char iot_TX_buf[IOT_TX_BUFFER_SIZE];                     // Allocate space for longer outgoing ESP32 commands.
volatile unsigned int iot_tx = 0;
volatile unsigned char pc_ready = 0;                     // Start with PC transmission disabled; the receive ISR changes this flag.

volatile unsigned char pc_tx_buffer[SERIAL_BUFFER_SIZE]; // Store characters waiting to be transmitted to the PC.
volatile unsigned int pc_tx_wr = 0;                      // Identify the next queue location to write.
volatile unsigned int pc_tx_rd = 0;                      // Identify the next queued character to transmit.

volatile unsigned char USB_Ring_Rx[SERIAL_BUFFER_SIZE];  // Store characters received from the PC until main can handle them.
volatile unsigned int usb_rx_wr = 0;                     // The UCA1 receive ISR writes at this position.
volatile unsigned int usb_rx_rd = 0;                     // Foreground code will read from this position.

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
    UCA0STATW &= ~UCLISTEN;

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
    iot_rx_dropped = 0;                    // Start this UART session with no recorded receive loss.
    iot_rx_fault = 0;
    iot_tx = 0;
    UCA0CTLW0 &= ~UCSWRST;
    UCA0IE = UCRXIE;                       // RX always on. Enable TX only to send.
}

// Function: Init_Serial_UCA1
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

    usb_rx_wr = 0; // Start storing received PC characters at the beginning of the ring.
    usb_rx_rd = 0; // Equal read and write positions indicate that no characters are waiting.
    pc_tx_wr = 0;                // Start the PC transmit queue at its first location.
    pc_tx_rd = 0;                // Equal read and write indices indicate an empty queue.
    pc_ready = 0;                // Require a new PC character whenever this UART is initialized.
    UCA1CTLW0 &= ~UCSWRST;       // Release the configured UCA1 peripheral from its software reset.
    UCA1IE = UCRXIE;             // Enable UCA1 receive interrupts; leave transmit interrupts disabled.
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
        if (length >= IOT_TX_BUFFER_SIZE - 1) return 0;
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
    if (++iot_rx_rd >= IOT_RX_RING_SIZE) iot_rx_rd = 0;
    return 1;
}


unsigned char UCA1_Transmit_Message(const char *message) {
    unsigned int length = 0;                            // Count message characters without including the terminating NUL.
    unsigned int i;                                     // Track which message character is being copied.
    unsigned int saved;                                 // Preserve the previous interrupt-enable state.

    while (message[length] != '\0') {                   // Examine the string;
        if (length >= SERIAL_BUFFER_SIZE - 1) {
            return 0;                                   // Reject a message that cannot fit in the queue.
        }
        length++;                                       // Count this character and examine the next one.
    }

    if (length == 0) {                                  // Check whether there is anything to send.
        return 0;                                       // Reject an empty message.
    }

    saved = __get_SR_register();                        // Save the CPU status before protecting the shared queue.
    __disable_interrupt();                              // Prevent the echo ISR from modifying the queue during this copy.

    if (!pc_ready || pc_tx_rd != pc_tx_wr) {             // Require a ready PC and an empty queue for this initial version.
        __bis_SR_register(saved & GIE);                 // Restore the previous interrupt-enable state.
        return 0;                                       // Let the caller retry later without waiting here.
    }

    for (i = 0; i < length; i++) {                       // Copy the bounded message into the queue.
        pc_tx_buffer[pc_tx_wr] = message[i];             // Store one character; do not transmit the terminating NUL.
        pc_tx_wr++;                                     // Advance the queue's write position.
        if (pc_tx_wr >= SERIAL_BUFFER_SIZE) {            // Check whether the write position reached the array's end.
            pc_tx_wr = 0;                               // Wrap back to the beginning of the ring.
        }
    }

    UCA1IE |= UCTXIE;                                    // Let the existing transmit ISR send the queued characters.
    __bis_SR_register(saved & GIE);                      // Restore interrupts after the queue update is complete.
    return 1;                                           // Report that the entire message was accepted.
}

// Queue one byte using the existing UCA0 transmit buffer and interrupt.
unsigned char UCA0_Transmit_Byte(unsigned char character) {
    if (UCA0IE & UCTXIE) {          // Check whether the transmit ISR still owns a queued message.
        return 0;                   // Busy: let main retry on its next pass.
    }

    iot_TX_buf[0] = character;       // Place this byte in the existing transmit buffer.
    iot_TX_buf[1] = '\0';            // Tell the existing ISR to stop after sending the first byte.
    iot_tx = 0;                     // Start transmission at the first buffer position.
    UCA0IE |= UCTXIE;               // Allow the UART-ready interrupt to transmit the byte.
    return 1;                       // Report that the byte was accepted.
}

// Queue one byte for the PC without waiting for serial transmission.
unsigned char UCA1_Transmit_Byte(unsigned char character) {
    unsigned int saved;             // Preserve the previous interrupt-enable state.
    unsigned int next;              // Calculate the next queue position before storing anything.

    saved = __get_SR_register();    // Remember whether interrupts were enabled.
    __disable_interrupt();          // Protect the shared PC transmit queue during this update.

    next = pc_tx_wr + 1;            // Calculate the position after the newly queued byte.
    if (next >= SERIAL_BUFFER_SIZE) {
        next = 0;                   // Wrap the write position at the end of the array.
    }

    if (!pc_ready || next == pc_tx_rd) { // Require PC readiness and room in the queue.
        __bis_SR_register(saved & GIE); // Restore the previous interrupt-enable state.
        return 0;                   // Leave the queue unchanged so main can retry.
    }

    pc_tx_buffer[pc_tx_wr] = character; // Store the byte before publishing the new write position.
    pc_tx_wr = next;                // Make the queued byte available to the transmit ISR.
    UCA1IE |= UCTXIE;               // Enable transmission whenever the UART can accept a byte.
    __bis_SR_register(saved & GIE); // Restore the previous interrupt-enable state.
    return 1;                       // Report that the byte was accepted.
}

