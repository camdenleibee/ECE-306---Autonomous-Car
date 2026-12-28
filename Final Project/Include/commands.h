// Assemble authenticated text commands from each TCP client's byte stream.
#ifndef COMMANDS_H
#define COMMANDS_H

#define COMMAND_PIN "1019"            // Temporary test PIN: replace these four digits before the demo.
#define COMMAND_PIN_LENGTH (4)        // This stage uses a fixed four-digit PIN.
#define COMMAND_TOKEN_LENGTH (10)     // Each token is ^, four PIN digits, an operation letter, and four decimal argument digits.
#define COMMAND_LINE_SIZE (64)        // Store up to 63 characters plus NUL per connected client.
#define COMMAND_QUEUE_SIZE (8)        // Bound queued movements instead of allocating memory dynamically.
#define COMMAND_CLIENTS (5)           // ESP32 connection IDs range from zero through four.
#define COMMAND_PARTIAL_TIMEOUT_MS (5000UL) // Discard an incomplete line after five seconds without another byte.

#define COMMAND_ERROR_FORMAT (1)      // Invalid token layout, direction, or numeric field.
#define COMMAND_ERROR_PIN (2)         // At least one token has the wrong PIN.
#define COMMAND_ERROR_DURATION (3)    // Duration must be between 0001 and 9999 milliseconds.
#define COMMAND_ERROR_FULL (4)        // The whole line cannot fit in the movement queue.
#define COMMAND_ERROR_LENGTH (5)      // The input line exceeded its bounded storage.
#define COMMAND_ERROR_TIMEOUT (6)     // A client stopped midway through a line.
#define COMMAND_ERROR_TRANSPORT (7)   // Lost connection/framing invalidated pending network work.
#define COMMAND_ERROR_MODE (9)         // Command is unavailable in this course phase.
#define COMMAND_ERROR_STOP_PENDING (8) // Discard further input until foreground handles a pending stop.

#define COMMAND_MODE_LOCKED (0)        // Accept only emergency stop.
#define COMMAND_MODE_FLOOR  (1)        // Timed drive, arrival, and poster handoff.
#define COMMAND_MODE_EXIT   (2)        // Accept the outward exit during circle following.

extern unsigned char commands_handoff_pending; // A queued poster batch owns subsequent floor execution.
extern unsigned char commands_mode;   // Current foreground-only parser eligibility.

typedef struct {
    unsigned char direction;         // Operation letter: drive, mark a pad, start the poster, exit, or stop.
    unsigned int duration_ms;        // Milliseconds, pad number, or zero depending on operation.
    unsigned char link;              // Remember which client supplied the command.
} DriveCommand;

void Commands_Init(void);             // Clear assembly state, queue, and debug counters at startup.
void Commands_Receive_Byte(unsigned char link, unsigned char character); // Assemble one client's line across TCP chunks.
void Commands_Process(void);          // Check incomplete-line deadlines once per foreground pass.
void Commands_Reset_Link(unsigned char link); // Discard partial input when a client disconnects or its ID is reused.
void Commands_Abort(void);            // Clear queued commands and partial input after a transport/link failure.
void Commands_Clear_Queued(void);     // Cancel queue and partial input without erasing debug counters.
unsigned char Commands_Read(DriveCommand *command); // The motor executor removes the oldest validated movement.

extern volatile unsigned int commands_accepted; // Count validated commands successfully placed in the queue.
extern volatile unsigned int command_lines_rejected; // Count rejected nonempty lines and partial-line timeouts.
extern volatile unsigned char commands_queued; // Show the current queue depth in CCS.
extern volatile unsigned char command_last_error; // Preserve the most recent rejection category.
extern DriveCommand command_last_accepted; // Inspect the last accepted direction, duration, and client in CCS.
extern volatile unsigned char commands_stop_requested; // Set by a validated phone stop, SW1 ISR, or transport failure.
extern volatile unsigned int commands_stops_received; // Count authenticated phone-stop requests separately from queued movements.

#endif
