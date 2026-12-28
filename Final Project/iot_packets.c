//------------------------------------------------------------------------------
// File: iot_packets.c
// Purpose: Separate +IPD,<link>,<length>:<payload> data from ESP32 status lines.
// TCP may split or combine application messages; command assembly belongs above this layer.
//------------------------------------------------------------------------------
#include <string.h>                   // Copy complete chunks into the caller's buffer.
#include "Include/iot_packets.h"      // Declare bounded packet storage and its public interface.
#include "Include/project_time.h"     // Time incomplete headers and payloads without blocking.

#define PACKET_QUEUE_DEPTH (2)        // Retain two complete chunks without allocating large message arrays.
#define FRAME_TIMEOUT_MS (5000UL)     // A partial UART frame must finish within five seconds of its latest byte.
#define MAX_FRAME_LENGTH (65535UL)    // Bound numeric parsing before storing the length in a 16-bit value.
#define MAX_LINK_ID (4)               // CIPMUX=1 assigns ESP32 connection IDs zero through four.
#define RX_TEXT (0)                  // Ordinary AT-response text is sent to the existing line parser.
#define RX_PREFIX (1)                // Hold a possible +IPD, prefix until it is confirmed.
#define RX_LINK (2)                  // Parse the connection ID before the second comma.
#define RX_LENGTH (3)                // Parse the advertised payload length before the colon.
#define RX_PAYLOAD (4)               // Consume exactly the advertised number of payload bytes.
#define RX_HALTED (5)                // Lost framing requires a fresh startup rather than guessing at commands.

static const char packet_prefix[] = "+IPD,"; // Match only at a status-line or completed-payload boundary.
static void (*status_sink)(unsigned char); // Callback that handles non-payload UART bytes in iot.c.
static void (*payload_sink)(unsigned char, unsigned char); // Deliver client data directly, independently of diagnostic chunk storage.
static unsigned char rx_state;
static unsigned char text_boundary;
static unsigned char prefix_used;
static unsigned char header_digits;
static unsigned char frame_link;
static unsigned int frame_length;
static unsigned int remaining;
static unsigned int payload_used;
static unsigned char keep_payload;
static unsigned long last_frame_byte;
static unsigned char payloads[PACKET_QUEUE_DEPTH][IOT_PAYLOAD_MAX]; // Bounded storage for complete data chunks.
static unsigned int lengths[PACKET_QUEUE_DEPTH]; // Preserve binary lengths independently of NUL characters.
static unsigned char links[PACKET_QUEUE_DEPTH]; // Keep the originating client ID with each chunk.
static unsigned char queue_wr;
static unsigned char queue_rd;
static unsigned char queue_count;

volatile unsigned int iot_packets_received = 0; // Preserve counters for observation in CCS.
volatile unsigned int iot_packets_dropped = 0;
volatile unsigned int iot_packets_oversized = 0;
volatile unsigned int iot_packet_errors = 0;

static void Emit_Status(unsigned char character) {
    status_sink(character);                   // Feed only AT/status text into the line-oriented parser.
    text_boundary = character == '\r' || character == '\n'; // Allow a new IPD prefix at the next line boundary.
}

static void Receive_Text(unsigned char character) {
    if (text_boundary && character == '+') {
        prefix_used = 1;                      // Delay the leading + until we know whether this is TCP data.
        rx_state = RX_PREFIX;
        last_frame_byte = Time_Now();
    } else {
        Emit_Status(character);               // Ordinary response text retains its original byte order.
    }
}

void IOT_Packets_Init(void (*status_byte)(unsigned char),
                      void (*payload_byte)(unsigned char, unsigned char)) {
    status_sink = status_byte;                 // Install the existing response parser as the status callback.
    payload_sink = payload_byte;               // Install the per-client application stream consumer.
    rx_state = RX_TEXT;
    text_boundary = 1;                        // A frame may begin at the very first received byte.
    prefix_used = header_digits = 0;
    frame_link = 0;
    frame_length = remaining = payload_used = 0;
    keep_payload = 0;
    last_frame_byte = Time_Now();
    queue_wr = queue_rd = queue_count = 0;      // Discard stale chunks from any earlier startup.
    iot_packets_received = iot_packets_dropped = 0;
    iot_packets_oversized = iot_packet_errors = 0;
}

void IOT_Packets_Abort(void) {
    if (rx_state != RX_HALTED) {
        iot_packet_errors++;                  // Count one framing fault, not one error per following byte.
    }
    rx_state = RX_HALTED;                     // Do not treat arbitrary remaining payload as new commands.
    queue_count = 0;                          // Invalidate queued input after a transport/framing fault.
    queue_rd = queue_wr = 0;
}

void IOT_Packets_Process(void) {
    if (rx_state != RX_TEXT && rx_state != RX_HALTED &&
        Time_Now() - last_frame_byte >= FRAME_TIMEOUT_MS) {
        IOT_Packets_Abort();                  // An incomplete frame cannot silently consume future commands forever.
    }
}

void IOT_Packets_Receive(unsigned char character) {
    unsigned int i;
    unsigned int digit;

    if (rx_state == RX_HALTED) return;         // Reinitialize after an explicit transport fault.
    if (rx_state == RX_TEXT) {
        Receive_Text(character);
        return;
    }
    last_frame_byte = Time_Now();             // Receipt of another byte advances the frame's activity deadline.

    if (rx_state == RX_PREFIX) {
        if (character == packet_prefix[prefix_used]) {
            prefix_used++;
            if (prefix_used == sizeof(packet_prefix) - 1) {
                rx_state = RX_LINK;           // The prefix is complete; begin the connection-ID field.
                header_digits = 0;
                frame_link = 0;
            }
        } else {
            rx_state = RX_TEXT;               // A different + response must go back to the status parser.
            for (i = 0; i < prefix_used; i++) Emit_Status(packet_prefix[i]); // Replay the short held prefix.
            Receive_Text(character);
        }
        return;
    }

    if (rx_state == RX_LINK) {
        if (character >= '0' && character <= '4' && header_digits == 0) {
            frame_link = character - '0';
            header_digits = 1;
        } else if (character == ',' && header_digits == 1 && frame_link <= MAX_LINK_ID) {
            rx_state = RX_LENGTH;
            frame_length = 0;
            header_digits = 0;
        } else {
            IOT_Packets_Abort();              // Unsupported headers must not be guessed into a payload length.
        }
        return;
    }

    if (rx_state == RX_LENGTH) {
        if (character >= '0' && character <= '9') {
            digit = character - '0';
            if (header_digits >= 5 || frame_length > (MAX_FRAME_LENGTH - digit) / 10UL) {
                IOT_Packets_Abort();          // Reject numeric overflow before multiplication on the 16-bit CPU.
                return;
            }
            frame_length = frame_length * 10U + digit;
            header_digits++;
        } else if (character == ':' && header_digits != 0) {
            remaining = frame_length;
            payload_used = 0;
            keep_payload = frame_length <= IOT_PAYLOAD_MAX && queue_count < PACKET_QUEUE_DEPTH;
            if (frame_length > IOT_PAYLOAD_MAX) iot_packets_oversized++; // Omit only the diagnostic copy of a large payload.
            else if (queue_count == PACKET_QUEUE_DEPTH) iot_packets_dropped++; // Preserve older diagnostic copies.
            rx_state = remaining == 0 ? RX_TEXT : RX_PAYLOAD;
            if (remaining == 0) text_boundary = 1; // An empty data indication has no stored chunk.
        } else {
            IOT_Packets_Abort();
        }
        return;
    }

    // Payload is binary data: embedded CR/LF, OK, and +IPD text have no special meaning here.
    payload_sink(frame_link, character);      // Always deliver bytes to command assembly, even if the diagnostic queue is full.
    if (keep_payload) payloads[queue_wr][payload_used++] = character;
    remaining--;
    if (remaining == 0) {
        if (keep_payload) {
            lengths[queue_wr] = frame_length;  // Publish only a completely received chunk.
            links[queue_wr] = frame_link;
            queue_wr++;
            if (queue_wr >= PACKET_QUEUE_DEPTH) queue_wr = 0;
            queue_count++;
            iot_packets_received++;
        }
        rx_state = RX_TEXT;
        text_boundary = 1;                   // Another IPD frame may follow immediately without CR/LF.
    }
}

unsigned char IOT_Packets_Read(unsigned char *data, unsigned int capacity,
                              unsigned int *length, unsigned char *link) {
    if (queue_count == 0 || lengths[queue_rd] > capacity) return 0; // Never remove a chunk that cannot fit.
    *length = lengths[queue_rd];
    *link = links[queue_rd];
    memcpy(data, payloads[queue_rd], *length);  // Copy binary data using its length rather than strlen.
    queue_rd++;
    if (queue_rd >= PACKET_QUEUE_DEPTH) queue_rd = 0;
    queue_count--;
    return 1;                                // The application may assemble commands across multiple chunks.
}
