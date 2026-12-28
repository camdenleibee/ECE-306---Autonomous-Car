//------------------------------------------------------------------------------
// File: serial_state_machine.c
// Purpose: Consume each receive ring once, bridge PC/ESP32 bytes, and parse local PC commands.
// ESP32 configuration, response parsing, and network display are delegated to iot.c.
//------------------------------------------------------------------------------
#include "msp430.h"         // Briefly protect receive-ring fault recovery from interrupts.
#include "Include/macros.h" // Use shared TRUE/FALSE values.
#include "Include/serial.h" // Access receive rings and UART transmit functions.
#include "Include/iot.h"    // Call the ESP32 module through its public interface.

#define IOT_RX_SERVICE_BUDGET (16) // Bound foreground work while draining more than one byte per main-loop pass.

volatile unsigned int iot_pc_mirror_dropped = 0; // Diagnostic loss in the optional PC mirror does not block network parsing.

static unsigned char local_active = FALSE; // Track whether we are collecting a command that started with ^.
static unsigned char local_code = 0;       // Remember the first character after the opening ^.
static unsigned char local_length = 0;     // Count command characters, saturating at two to detect excess input.
static unsigned char skip_local_lf = FALSE; // Discard the LF following a local command's terminating CR.
static const char *local_reply = 0;        // Hold a pending response until the PC transmit queue accepts it.

// Initialize the serial bridge, then initialize the independent ESP32 state machine.
void Serial_App_Init(void) {
    Init_Serial_UCA0(SERIAL_115200); // Configure the ESP32 UART before its setup module can queue commands.
    local_active = FALSE;           // Begin outside a local MSP430 command.
    local_code = 0;                 // Clear any previous local command character.
    local_length = 0;               // Begin with no collected local command characters.
    skip_local_lf = FALSE;          // Do not discard the first incoming PC character.
    local_reply = 0;                // Begin without a pending local response.
    IOT_Init();                    // Reset ESP32 setup, retry diagnostics, and network-display information.
}

// Return TRUE if this byte was consumed, or FALSE if it needs to be retried.
static unsigned char Process_PC_Byte(unsigned char character) {
    if (skip_local_lf) {                    // Check for the optional LF after a local command's CR.
        skip_local_lf = FALSE;             // Apply this special handling to only the next character.
        if (character == '\n') {
            return TRUE;                   // Consume that LF without forwarding it to the ESP32.
        }
    }

    if (local_active) {                     // Collect a local command instead of forwarding its characters.
        if (character == '\r') {           // CR marks the end of the local command.
            if (local_length == 1 && local_code == '^') {
                local_reply = "\r\nI'm here\r\n"; // Recognize ^^ and prepare the MSP430's response.
            } else {
                local_reply = "\r\nUnknown command\r\n"; // Reject unsupported or incorrectly sized commands.
            }

            local_active = FALSE;          // Finish collecting this command.
            skip_local_lf = TRUE;          // Prevent its following LF from reaching the ESP32.
        } else {
            if (local_length == 0) {
                local_code = character;    // Remember the first character after the opening ^.
            }
            if (local_length < 2) {
                local_length++;            // Stop counting at two; any length above one is invalid here.
            }
        }
        return TRUE;                       // Local command characters have been handled.
    }

    if (character == '^') {                // The opening ^ selects the local-command path.
        local_active = TRUE;               // Start collecting characters for the MSP430.
        local_length = 0;                  // Begin with no command characters collected.
        local_code = 0;                    // Clear the previous command code.
        return TRUE;                       // Keep this opening ^ away from the ESP32.
    }

    if (!UCA0_Transmit_Byte(character)) return FALSE; // Retry if the ESP32 UART is busy.
    IOT_PC_Byte_Sent(character);            // Defer automatic AT traffic while a manual line is in progress.
    return TRUE;
}

void Serial_NonBlocking(void) {
    unsigned char character;               // Hold one byte while processing each direction.
    unsigned char serviced;                // Bound receive processing to preserve time for LCD and motor tasks.
    unsigned int saved;                    // Preserve interrupt state while checking for lost UART bytes.

    for (serviced = 0; serviced < IOT_RX_SERVICE_BUDGET; serviced++) {
        saved = __get_SR_register();       // Make the fault check and ring discard one atomic action.
        __disable_interrupt();
        if (iot_rx_fault) {
            iot_rx_rd = iot_rx_wr;         // Discard bytes whose framing can no longer be trusted.
            iot_rx_fault = 0;
            __bis_SR_register(saved & GIE);
            IOT_Transport_Fault();         // Handle parsing and LCD changes outside the ISR.
            break;
        }
        __bis_SR_register(saved & GIE);
        if (iot_rx_rd == iot_rx_wr) break; // Stop immediately when no byte is waiting.
        character = IOT_Ring_Rx[iot_rx_rd]; // This remains the only active reader of the receive ring.
        iot_rx_rd++;
        if (iot_rx_rd >= IOT_RX_RING_SIZE) iot_rx_rd = 0;
        IOT_Receive_Byte(character);        // Parse every byte regardless of PC connection state.
        if (pc_ready && !UCA1_Transmit_Byte(character)) {
            iot_pc_mirror_dropped++;        // Keep receiving network data even if diagnostic output cannot keep up.
        }
    }
    IOT_Process();                         // Process received responses before scheduling the next AT command.

    if (local_reply != 0) {                // Check whether a local response is waiting to be queued.
        if (UCA1_Transmit_Message(local_reply)) {
            local_reply = 0;               // Clear the pending response only after the queue accepts it.
        }
    }

    // Pause PC command consumption while a previous local response is pending.
    // Allow manual commands after setup finishes or fails.
    if (IOT_PC_Available() &&
        local_reply == 0 && usb_rx_rd != usb_rx_wr) {
        character = USB_Ring_Rx[usb_rx_rd]; // Inspect the oldest unread PC byte.

        if (Process_PC_Byte(character)) {  // Consume it only after parsing or forwarding succeeds.
            usb_rx_rd++;
            if (usb_rx_rd >= SERIAL_BUFFER_SIZE) {
                usb_rx_rd = 0;             // Wrap the PC receive ring's read position.
            }
        }
    }

}
