//------------------------------------------------------------------------------
// File: commands.c
// Purpose: Convert per-client TCP streams into complete, validated drive and course requests.
// A line contains one or more adjacent ^1234F2000 tokens, terminated by CR or LF.
// All tokens in a line are validated before any are queued. No motor calls belong here.
//------------------------------------------------------------------------------
#include <string.h>                   // Compare PIN bytes and clear fixed-size startup state.
#include "Include/commands.h"         // Declare command format, queue capacity, and diagnostics.
#include "Include/project_time.h"     // Time partial lines without blocking.

#define COMMAND_FIRST_PAD (1)          // The course starts reporting arrivals at Pad 1.
#define COMMAND_LAST_PAD  (8)          // Allow the same arrival command through Pad 8.

static const char command_pin[] = COMMAND_PIN; // Keep the expected PIN in program storage.
typedef char CommandPinMustHaveFourDigits[(sizeof(command_pin) == COMMAND_PIN_LENGTH + 1) ? 1 : -1]; // Catch an accidental PIN-length change at build time.
static char client_lines[COMMAND_CLIENTS][COMMAND_LINE_SIZE]; // Each client has independent assembly storage.
static unsigned char client_lengths[COMMAND_CLIENTS]; // Remember how much of each line has arrived.
static unsigned char client_discard[COMMAND_CLIENTS]; // Reject the remainder of an oversized or timed-out line.
static unsigned long client_last_byte[COMMAND_CLIENTS]; // Track each client's independent partial-line deadline.
static DriveCommand command_queue[COMMAND_QUEUE_SIZE]; // Preserve accepted movements in FIFO order.
static unsigned char command_wr;
static unsigned char command_rd;
unsigned char commands_handoff_pending; // Keep later floor commands out once the handoff line is accepted.
unsigned char commands_mode;           // Zero at boot, before calibration or Wi-Fi is ready.

volatile unsigned int commands_accepted = 0;
volatile unsigned int command_lines_rejected = 0;
volatile unsigned char commands_queued = 0;
volatile unsigned char command_last_error = 0;
DriveCommand command_last_accepted;
volatile unsigned char commands_stop_requested = 0;
volatile unsigned int commands_stops_received = 0;

static void Reject_Line(unsigned char reason) {
    command_lines_rejected++;             // Report rejection without trying to execute any movement.
    command_last_error = reason;
}

// Validate one fixed-size token without changing queue state.
static unsigned char Parse_Token(const char *token, unsigned char link, DriveCommand *command) {
    unsigned int i;
    unsigned int duration = 0;
    if (token[0] != '^') return COMMAND_ERROR_FORMAT; // A valid token always has the start marker.
    if (memcmp(&token[1], command_pin, COMMAND_PIN_LENGTH) != 0) return COMMAND_ERROR_PIN;
    for (i = 6; i < COMMAND_TOKEN_LENGTH; i++) {
        if (token[i] < '0' || token[i] > '9') return COMMAND_ERROR_FORMAT;
        duration = duration * 10U + (token[i] - '0'); // Four digits fit in the MCU's unsigned int.
    }
    switch (token[5]) {
        case 'S': case 'X': case 'Y':
            if (duration != 0) return COMMAND_ERROR_DURATION; // Stop and exit use fixed firmware settings.
            break;
        case 'F': case 'B': case 'L': case 'R':
            if (duration == 0) return COMMAND_ERROR_DURATION; // Timed floor movements require a positive duration.
            break;
        case 'P':
            if (duration < COMMAND_FIRST_PAD || duration > COMMAND_LAST_PAD)
                return COMMAND_ERROR_DURATION; // Accept only numbered arrival pads.
            break;
        case 'A': case 'C':
            break;                         // Start sensing immediately or after a timed blind entry.
        default:
            return COMMAND_ERROR_FORMAT;
    }
    command->direction = token[5];
    command->duration_ms = duration;
    command->link = link;
    return 0;                             // Zero means every field is valid.
}

static void Finish_Line(unsigned char link) {
    unsigned int offset;
    unsigned char count;
    unsigned char error;
    DriveCommand parsed;

    if (client_lengths[link] == 0) return; // Ignore blank lines and the LF that follows an already handled CR.
    if (client_lengths[link] % COMMAND_TOKEN_LENGTH != 0) {
        Reject_Line(COMMAND_ERROR_FORMAT);
        return;
    }
    count = client_lengths[link] / COMMAND_TOKEN_LENGTH;
    for (offset = 0; offset < client_lengths[link]; offset += COMMAND_TOKEN_LENGTH) {
        error = Parse_Token(&client_lines[link][offset], link, &parsed);
        if (error != 0) {
            Reject_Line(error);            // Reject the entire batch, including valid tokens before the bad one.
            return;
        }
        if (parsed.direction == 'S' || parsed.direction == 'X' || parsed.direction == 'Y') {
            if (count != 1) {
                Reject_Line(COMMAND_ERROR_FORMAT); // Stop and exit each require their own TCP line.
                return;
            }
        }
        if ((parsed.direction == 'A' || parsed.direction == 'C') &&
            offset + COMMAND_TOKEN_LENGTH != client_lengths[link]) {
            Reject_Line(COMMAND_ERROR_FORMAT);     // Timed setup moves may precede the final autonomous handoff.
            return;
        }
        if (parsed.direction != 'S' &&
            (commands_handoff_pending ||
             commands_mode != ((parsed.direction == 'X' || parsed.direction == 'Y') ?
                               COMMAND_MODE_EXIT : COMMAND_MODE_FLOOR))) {
            Reject_Line(COMMAND_ERROR_MODE);       // Reject the whole line if it was sent at the wrong time.
            return;
        }
    }
    if (parsed.direction == 'S') {
        Commands_Clear_Queued();          // Let an authenticated stop bypass a full movement queue.
        commands_stop_requested = 1;
        commands_stops_received++;
        command_last_accepted = parsed;
        return;
    }
    if (commands_stop_requested) {
        Reject_Line(COMMAND_ERROR_STOP_PENDING); // Do not rebuild an old queue while a stop is being handled.
        return;
    }
    if (count > COMMAND_QUEUE_SIZE - commands_queued) {
        Reject_Line(COMMAND_ERROR_FULL);   // Never accept half a batch because the queue ran out of space.
        return;
    }
    for (offset = 0; offset < client_lengths[link]; offset += COMMAND_TOKEN_LENGTH) {
        Parse_Token(&client_lines[link][offset], link, &parsed); // Validation already passed; now commit in order.
        command_queue[command_wr] = parsed;
        command_last_accepted = parsed;    // Preserve the latest decoded fields for the current hardware test.
        command_wr++;
        if (command_wr >= COMMAND_QUEUE_SIZE) command_wr = 0;
        commands_queued++;
        commands_accepted++;
    }
    if (parsed.direction == 'A' || parsed.direction == 'C')
        commands_handoff_pending = 1;    // Reserve the already validated batch through motor handoff.
}

void Commands_Reset_Link(unsigned char link) {
    if (link >= COMMAND_CLIENTS) return;
    client_lengths[link] = 0;              // Prevent fragments from an old connection joining a new client's text.
    client_discard[link] = 0;
    client_lines[link][0] = '\0';
    client_last_byte[link] = Time_Now();
}

void Commands_Init(void) {
    unsigned char link;
    command_wr = command_rd = 0;
    commands_handoff_pending = 0;
    commands_queued = 0;
    commands_mode = COMMAND_MODE_LOCKED;
    commands_accepted = command_lines_rejected = 0;
    command_last_error = 0;
    commands_stop_requested = 0;
    commands_stops_received = 0;
    memset(&command_last_accepted, 0, sizeof(command_last_accepted)); // Start without a previous accepted movement.
    for (link = 0; link < COMMAND_CLIENTS; link++) Commands_Reset_Link(link);
}

void Commands_Clear_Queued(void) {
    unsigned char link;
    command_wr = command_rd = 0;
    commands_handoff_pending = 0;
    commands_queued = 0;                   // Pending movements are no longer trusted after transport loss.
    for (link = 0; link < COMMAND_CLIENTS; link++) Commands_Reset_Link(link);
}

void Commands_Abort(void) {
    Commands_Clear_Queued();              // Cancel future moves and incomplete input after a link or framing failure.
    command_last_error = COMMAND_ERROR_TRANSPORT;
    commands_stop_requested = 1;          // Also stop a request that the executor already removed from the queue.
}

void Commands_Receive_Byte(unsigned char link, unsigned char character) {
    if (link >= COMMAND_CLIENTS) return;
    client_last_byte[link] = Time_Now();    // A new byte refreshes only this client's inactivity deadline.
    if (character == '\r' || character == '\n') {
        if (!client_discard[link]) Finish_Line(link); // Act only on a complete line, not an arbitrary TCP chunk.
        Commands_Reset_Link(link);        // The next byte starts a fresh application line.
        return;
    }
    if (client_discard[link]) return;      // Keep discarding until a real line boundary, avoiding suffix interpretation.
    if (client_lengths[link] >= COMMAND_LINE_SIZE - 1) {
        Reject_Line(COMMAND_ERROR_LENGTH);
        client_discard[link] = 1;          // Reject an overlong line instead of wrapping into unrelated memory.
        client_lengths[link] = 0;
        return;
    }
    client_lines[link][client_lengths[link]++] = character;
    client_lines[link][client_lengths[link]] = '\0'; // Maintain a debug-friendly string without relying on strlen.
}

void Commands_Process(void) {
    unsigned char link;
    unsigned long now = Time_Now();        // Take one clock snapshot for the bounded five-client scan.
    for (link = 0; link < COMMAND_CLIENTS; link++) {
        if (!client_discard[link] && client_lengths[link] != 0 &&
            now - client_last_byte[link] >= COMMAND_PARTIAL_TIMEOUT_MS) {
            Reject_Line(COMMAND_ERROR_TIMEOUT);
            client_discard[link] = 1;      // Late fragments cannot become a different valid command.
            client_lengths[link] = 0;
        }
    }
}

unsigned char Commands_Read(DriveCommand *command) {
    if (commands_queued == 0) return 0;    // Return immediately when there is no validated movement waiting.
    *command = command_queue[command_rd];  // The future executor will own this copied movement request.
    command_rd++;
    if (command_rd >= COMMAND_QUEUE_SIZE) command_rd = 0;
    commands_queued--;
    return 1;
}
