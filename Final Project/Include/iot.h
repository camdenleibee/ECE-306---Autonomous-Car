// ESP32 behavior exposed to the serial bridge; implementation details stay in iot.c.
#ifndef IOT_H
#define IOT_H
#include "iot_packets.h" // Provide bounded chunk sizes and reception diagnostics.

void IOT_Init(void);                        // Initialize configuration state after the UART and timer are ready.
void IOT_Process(void);                     // Advance automatic setup or service the keepalive without waiting.
void IOT_Receive_Byte(unsigned char character); // Parse one received ESP32 byte in foreground code.
void IOT_PC_Byte_Sent(unsigned char character); // Keep pings out of a manual AT command.
unsigned char IOT_PC_Available(void);        // Report whether manual PC commands may use the ESP32 UART.
void IOT_Show_Setup_Status(void);          // Restore the Wi-Fi status when calibration releases the display.
void IOT_Show_Course_IP(void);              // Put cached IP halves on the middle course rows.
unsigned char IOT_Ready(void);               // Permit motion only after automatic Wi-Fi/TCP setup completed.
void IOT_Restore_Display(void);             // Restore SSID/IP rows when movement status is no longer needed.
void IOT_Transport_Fault(void);              // Invalidate framing after UART byte loss; restart to recover.

extern char iot_last_message[IOT_PAYLOAD_MAX + 1]; // Latest TCP chunk, with an extra NUL for easy CCS inspection.
extern unsigned int iot_last_message_length; // Use this binary length; a TCP chunk may contain NUL bytes.
extern unsigned char iot_last_link;          // Identify the client that supplied the latest chunk.
extern volatile unsigned int iot_messages_seen; // Count chunks consumed by this temporary reception test.

#endif
