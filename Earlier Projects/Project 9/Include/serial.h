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
#define IOT_RX_RING_SIZE (128) // Give ESP32 receive bursts extra headroom without enlarging every buffer.
#define IOT_TX_BUFFER_SIZE (64) // Allow room for the home Wi-Fi join command and its terminating NUL.

// A0 RX: the ISR owns the write index and foreground owns the read index.
// One slot is left unused so equal indices always mean the ring is empty.
extern volatile unsigned char IOT_Ring_Rx[IOT_RX_RING_SIZE];
extern volatile unsigned int iot_rx_dropped; // Count bytes rejected when the ESP32 receive ring fills.
extern volatile unsigned char iot_rx_fault; // Let foreground code invalidate a stream after lost UART bytes.
extern volatile unsigned int iot_rx_wr;
extern volatile unsigned int iot_rx_rd;
extern volatile unsigned char pc_tx_buffer[SERIAL_BUFFER_SIZE]; // Access the queue defined in serial.c.
extern volatile unsigned int pc_tx_wr;                         // Access the queue's write position.
extern volatile unsigned int pc_tx_rd;                         // Access the queue's read position.

extern volatile unsigned char USB_Ring_Rx[SERIAL_BUFFER_SIZE]; // Access the PC receive array defined in serial.c.
extern volatile unsigned int usb_rx_wr;                       // Access the receive ring's write position.
extern volatile unsigned int usb_rx_rd;                       // Access the receive ring's read position.

// A0 TX: the foreground copies a complete message before enabling TX interrupts.
extern char iot_TX_buf[IOT_TX_BUFFER_SIZE];                 // Declare the separately sized ESP32 command-transmit buffer.
extern volatile unsigned int iot_tx;

// Last characters read from the hardware RX buffers, visible in CCS.
extern volatile unsigned char uca0_rx_test;
extern volatile unsigned char uca1_rx_test;

extern volatile unsigned char pc_ready; // Refer to the shared flag whose storage is defined in serial.c.


void Init_Serial_UCA0(char speed);
void Init_Serial_UCA1(char speed);
unsigned char UCA0_Serial_Busy(void);
unsigned char UCA0_Transmit_Message(const char *message);
unsigned char UCA0_Read_Character(unsigned char *character);
unsigned char UCA1_Transmit_Message(const char *message); // Queue a PC message; return 1 if accepted or 0 if unavailable.
unsigned char UCA0_Transmit_Byte(unsigned char character); // Queue one byte for J9/the ESP32.
unsigned char UCA1_Transmit_Byte(unsigned char character); // Queue one byte for the PC.
void Serial_App_Init(void);
void Serial_NonBlocking(void);
#endif
