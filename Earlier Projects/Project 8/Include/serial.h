//------------------------------------------------------------------------------
// File Name: serial.h
// Description: Baud selections, A0 buffers shared with the UART ISR, and the
//              foreground serial task for the Project 8 J9 connection.
//------------------------------------------------------------------------------
#ifndef SERIAL_H
#define SERIAL_H

#define SERIAL_115200       (0)
#define SERIAL_460800       (1)
#define SERIAL_BUFFER_SIZE (32)

// A0 RX: the ISR owns the write index and foreground owns the read index.
// One slot is left unused so equal indices always mean the ring is empty.
extern volatile unsigned char IOT_Ring_Rx[SERIAL_BUFFER_SIZE];
extern volatile unsigned int iot_rx_wr;
extern volatile unsigned int iot_rx_rd;

// A0 TX: the foreground copies a complete message before enabling TX interrupts.
extern char iot_TX_buf[SERIAL_BUFFER_SIZE];
extern volatile unsigned int iot_tx;

// Last characters read from the hardware RX buffers, visible in CCS.
extern volatile unsigned char uca0_rx_test;
extern volatile unsigned char uca1_rx_test;

void Init_Serial_UCA0(char speed);
void Init_Serial_UCA1(char speed);
unsigned char UCA0_Serial_Busy(void);
unsigned char UCA0_Transmit_Message(const char *message);
unsigned char UCA0_Read_Character(unsigned char *character);
void Serial_App_Init(void);
void Serial_NonBlocking(void);

#endif
