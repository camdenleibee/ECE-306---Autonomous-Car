//------------------------------------------------------------------------------
// File Name: serial.h
// Description: UART baud selections, shared buffers, and HW8 foreground tasks.
// Author: Camden Leibee
// Date: October 30, 2026
//------------------------------------------------------------------------------
#ifndef SERIAL_H
#define SERIAL_H

#define SERIAL_115200       (0)
#define SERIAL_460800       (1)
#define SERIAL_BUFFER_SIZE (32)

// A1 RX: ISR writes, foreground reads. One unused slot distinguishes full/empty.
extern volatile unsigned char USB_Ring_Rx[SERIAL_BUFFER_SIZE];
extern volatile unsigned int usb_rx_wr;
extern volatile unsigned int usb_rx_rd;

// A1 TX: foreground fills the message, TX ISR sends one character at a time.
extern char usb_TX_buf[SERIAL_BUFFER_SIZE];
extern volatile unsigned int usb_tx;

// These show the last character actually received by each UART in CCS.
extern volatile unsigned char uca0_rx_test;
extern volatile unsigned char uca1_rx_test;

void Init_Serial_UCA0(char speed);
void Init_Serial_UCA1(char speed);
unsigned char UCA1_Transmit_Message(const char *message);
unsigned char UCA1_Read_Character(unsigned char *character);
unsigned char UCA1_Transmit_Busy(void);
void Serial_App_Init(void);
void Serial_NonBlocking(void);

#endif
