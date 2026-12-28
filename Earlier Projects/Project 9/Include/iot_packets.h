// Length-framed ESP32 TCP data; these functions run in the foreground, never in an ISR.
#ifndef IOT_PACKETS_H
#define IOT_PACKETS_H

#define IOT_PAYLOAD_MAX (64) // Maximum stored bytes in one ESP32 data chunk; this is not a command-length limit.

void IOT_Packets_Init(void (*status_byte)(unsigned char),
                      void (*payload_byte)(unsigned char, unsigned char)); // Route status text and every payload byte separately.
void IOT_Packets_Receive(unsigned char character); // Advance the framing state machine by one UART byte.
void IOT_Packets_Process(void); // Check an incomplete frame's deadline without waiting.
void IOT_Packets_Abort(void); // Fail closed after lost UART bytes; startup initialization restores reception.
unsigned char IOT_Packets_Read(unsigned char *data, unsigned int capacity,
                              unsigned int *length, unsigned char *link); // Remove one complete queued chunk if it fits.

extern volatile unsigned int iot_packets_received; // Number of complete chunks accepted this startup.
extern volatile unsigned int iot_packets_dropped; // Diagnostic chunk copies omitted when their queue is full; stream delivery still runs.
extern volatile unsigned int iot_packets_oversized; // Diagnostic copies omitted for large chunks; stream delivery still runs.
extern volatile unsigned int iot_packet_errors; // Malformed, interrupted, or timed-out framing events.

#endif
