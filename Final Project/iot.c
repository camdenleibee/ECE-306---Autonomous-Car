//------------------------------------------------------------------------------
// File: iot.c
// Purpose: Own ESP32 Wi-Fi/TCP setup, response parsing, join retries, keepalive, and network LCD rows.
// Serial hardware and receive-ring consumption remain in the serial modules.
//------------------------------------------------------------------------------
#include <string.h>                  // Compare response lines and prepare bounded LCD strings.
#include "Include/macros.h"          // Use the shared TRUE/FALSE definitions.
#include "Include/serial.h"          // Queue commands through the existing UART transport.
#include "Include/project_time.h"    // Read deadlines without blocking the main loop.
#include "Include/iot.h"             // Declare this module's public interface.
#include "Include/commands.h"        // Assemble validated requests without calling motor functions.

extern char display_line[4][11];     // Prepare rows owned by main and rendered by Display_Process.
extern volatile unsigned char display_changed; // Notify the display task of new row contents.
extern volatile unsigned char update_display;  // Request the initial display refresh.

#define CONFIG_WAIT_READY (0)        // Wait for the ESP32's startup announcement.
#define CONFIG_SEND       (1)        // Attempt to queue the next AT command.
#define CONFIG_WAIT_OK    (2)        // Wait for the current command's final response.
#define CONFIG_DONE       (3)        // All commands completed successfully.
#define CONFIG_FAILED     (4)        // A command failed or a timeout occurred.
#define CONFIG_TIMEOUT_MS (30000UL)  // Allow up to 30 seconds per startup or command stage.
#define CONFIG_LINE_SIZE  (96)       // Allow the longer CWJAP response to fit in one bounded process buffer.
#define WIFI_USE_HOME (1)            // Build for home when 1, or campus when 0.
#define CONFIG_BOOT_GRACE_MS (2000UL)  // Allow startup time before probing an ESP32 that did not announce ready.
#define CONFIG_RETRY_WAIT (5)          // Wait between explicitly rejected Wi-Fi join attempts.
#define CONFIG_RETRY_DELAY_MS (5000UL) // Leave five seconds between attempts while main keeps running.
#define CONFIG_MAX_JOIN_RETRIES (2)    // Permit two retries after the first attempt: three attempts total.
#define CONFIG_JOIN_INDEX (3)          // CWJAP is entry three in the current command table.
#define CONFIG_ERROR_TIMEOUT (1)       // No expected response or UART availability before the deadline.
#define CONFIG_ERROR_RESPONSE (2)      // ESP32 explicitly returned ERROR.
#define CONFIG_ERROR_FAIL (3)          // ESP32 explicitly returned FAIL.
#define NETWORK_SSID_SIZE (33)         // Store up to 32 SSID bytes plus the terminating NUL.
#define NETWORK_IP_SIZE   (16)         // Store the longest dotted IPv4 address plus its terminating NUL.
#define LCD_TEXT_WIDTH    (10)         // Each LCD row contains ten visible characters.
#define IP_HALF_SIZE       (9)         // Leading dot, two three-digit groups, separator dot, and NUL.
#define CONFIG_ERROR_DATA  (4)         // Setup completed without usable network-display information.
#define IOT_TCP_PORT_TEXT "8080"       // TCP clients connect to this port at the IP shown on the LCD.
#define CONFIG_ERROR_TRANSPORT (5)    // UART loss or invalid framing requires a restart before trusting network input.
#define CONFIG_ERROR_LINK (6)         // A previously configured Wi-Fi connection was lost.
#define IOT_PING_INTERVAL_MS (5000UL)  // Space keepalive attempts five seconds apart.
#define IOT_PING_HOST "8.8.8.8"        // Use Google's DNS IP directly to avoid a DNS lookup.

static const char * const config_commands[] = {
    "AT\r\n",                                       // Verify communication with the ESP32.
    "AT+SYSSTORE=0\r\n",                            // Apply subsequent settings without saving them to flash.
    "AT+CWMODE=1\r\n",                              // Select station mode: join an existing Wi-Fi network.
#if WIFI_USE_HOME
    "AT+CWJAP=\"YOUR_WIFI\",\"YOUR_WIFI_PASSWORD\"\r\n",
#else
    "AT+CWJAP=\"ncsu\",\"\"\r\n",                   // Use the campus network and Nomad registration.
#endif
    "AT+CIPMUX=1\r\n", // Enable multiple-connection mode, required before creating the TCP server.
    "AT+CIPDINFO=0\r\n", // Keep incoming headers in the supported +IPD,<link>,<length>: form.
    "AT+CIPRECVMODE=0\r\n", // Deliver received TCP bytes actively rather than waiting for a read command.
    "AT+CIPSERVER=1," IOT_TCP_PORT_TEXT "\r\n", // Start listening for TCP clients on the selected port.
    "AT+CIFSR\r\n", // Request the station IP and MAC addresses.
    "AT+CWJAP?\r\n" // Request the name of the network actually joined.
};

#define CONFIG_COMMAND_COUNT \
    (sizeof(config_commands) / sizeof(config_commands[0]))  // Calculate how many commands are in the table.

static unsigned long ping_last_activity;   // Start the interval at setup completion, a ping, or manual AT traffic.
static unsigned char ping_pending;        // Hold manual AT writes until the ESP32 finishes the current ping.
static unsigned char pc_line_open;        // Avoid injecting AT+PING inside a manual command.
static volatile unsigned int iot_pings_sent; // Watch the queued ping count in CCS.
static volatile unsigned int iot_pings_ok;   // Watch the successful ping count in CCS.

static unsigned char config_state;                          // Remember the current automatic-setup stage.
static unsigned int config_index;                           // Identify the command being sent or awaited.
static unsigned long config_started;                        // Timestamp the beginning of the current stage.
static char config_line[CONFIG_LINE_SIZE];                  // Assemble a response line outside the interrupt handler.
static unsigned int config_length;                          // Count characters currently stored in that line.
static unsigned char config_overflow;                       // Mark an overlong line so its truncated contents are ignored.
static unsigned char config_join_retries;                   // Count additional join attempts during this startup.
static volatile unsigned char config_error;                 // Preserve diagnostic writes for observation in the CCS debugger.
static volatile unsigned char config_join_error;            // Preserve the latest numeric +CWJAP failure for debugger inspection.
static char network_ssid[NETWORK_SSID_SIZE];                // Save the actual network name separately from the temporary response line.
static char network_ip[NETWORK_IP_SIZE];                    // Save the station's assigned IPv4 address.
static unsigned char network_ssid_valid;                    // Record whether a complete SSID was captured.
static unsigned char network_ip_valid;                      // Record whether a complete IP address was captured.
char iot_last_message[IOT_PAYLOAD_MAX + 1]; // Preserve the latest chunk for this reception milestone, without moving motors.
unsigned int iot_last_message_length = 0;
unsigned char iot_last_link = 0;
volatile unsigned int iot_messages_seen = 0; // Observe receipt in CCS even with Termite disconnected.


// Copy the first quoted field into a destination with a known capacity.
static unsigned char Copy_Quoted_Field(const char *line,
                                      char *destination,
                                      unsigned int capacity) {
    const char *first;
    const char *last;
    unsigned int length;

    first = strchr(line, '"');             // Find the opening quotation mark.
    if (first == 0) {
        return FALSE;                      // Reject a line without a quoted field.
    }

    first++;                               // Move past the quotation mark to the field's first character.
    last = strchr(first, '"');             // Find the closing quotation mark.
    if (last == 0) {
        return FALSE;                      // Reject an incomplete field.
    }

    length = last - first;                 // Count characters between the quotation marks.
    if (length == 0 || length >= capacity) {
        return FALSE;                      // Require nonempty data and room for the terminating NUL.
    }

    memcpy(destination, first, length);     // Copy only the field, without either quotation mark.
    destination[length] = '\0';            // Turn the saved characters into a C string.
    return TRUE;
}

// Center short text, or display its first ten characters when it is longer.
static void Center_LCD_Row(unsigned char row, const char *text) {
    unsigned int length;
    unsigned int start;

    length = strlen(text);                 // Measure the supplied string.
    if (length > LCD_TEXT_WIDTH) {
        length = LCD_TEXT_WIDTH;           // Limit displayed text to the LCD row's width.
    }

    memset(display_line[row], ' ', LCD_TEXT_WIDTH); // Erase old characters with spaces.
    display_line[row][LCD_TEXT_WIDTH] = '\0';       // Preserve a valid ten-character LCD string.
    start = (LCD_TEXT_WIDTH - length) / 2;         // Calculate the left padding for centering.
    memcpy(&display_line[row][start], text, length); // Copy the visible characters into place.
}

// Prepare the four network-information rows; return FALSE if information is missing.
static unsigned char Show_Network_Info(unsigned char course_rows) {
    const char *first_dot;
    const char *second_dot;
    const char *third_dot;
    unsigned int first_length;
    unsigned int second_length;
    char first_half[IP_HALF_SIZE];
    char second_half[IP_HALF_SIZE];

    if (!network_ssid_valid || !network_ip_valid) {
        return FALSE;                      // Do not display incomplete network information.
    }

    first_dot = strchr(network_ip, '.');    // Find the separator after the first IP group.
    if (first_dot == 0 || first_dot == network_ip) {
        return FALSE;
    }

    second_dot = strchr(first_dot + 1, '.'); // Find the split between the two LCD rows.
    if (second_dot == 0 || second_dot == first_dot + 1) {
        return FALSE;
    }

    third_dot = strchr(second_dot + 1, '.'); // Confirm that the remaining half has two groups.
    if (third_dot == 0 || third_dot == second_dot + 1 ||
        third_dot[1] == '\0' || strchr(third_dot + 1, '.') != 0) {
        return FALSE;                      // Reject missing groups or extra separators.
    }

    first_length = second_dot - network_ip; // Count characters in the first two groups.
    second_length = strlen(second_dot); // Count characters in the last two groups.
    if (first_length >= IP_HALF_SIZE || second_length >= IP_HALF_SIZE) {
        return FALSE;                      // Protect the temporary strings from overflow.
    }

    memcpy(first_half, network_ip, first_length); // Copy the first two groups without the second dot.
    first_half[first_length] = '\0';       // Terminate the first-half string.
    memcpy(second_half, second_dot, second_length); // Copy the remaining two groups.
    second_half[second_length] = '\0';     // Terminate the second-half string.

    if (course_rows) {
        Center_LCD_Row(1, first_half);      // Reserve the top and bottom rows for course status.
        Center_LCD_Row(2, second_half);
    } else {
        Center_LCD_Row(0, network_ssid);    // Show the connected network and both halves of the address.
        Center_LCD_Row(1, "IP address");
        Center_LCD_Row(2, first_half);
        Center_LCD_Row(3, second_half);
    }
    display_changed = TRUE;                // Let existing display processing update the physical LCD.
    return TRUE;
}

// Record a failure and schedule a bounded retry only after an explicit join rejection.
static void Auto_Config_Failure(unsigned char reason) {
    config_error = reason;                 // Preserve the reason even if a later retry succeeds.
    if (config_index == CONFIG_JOIN_INDEX &&
        (reason == CONFIG_ERROR_RESPONSE || reason == CONFIG_ERROR_FAIL) &&
        config_join_retries < CONFIG_MAX_JOIN_RETRIES) {
        config_join_retries++;             // Count the additional attempt being scheduled.
        config_state = CONFIG_RETRY_WAIT;  // Let main keep servicing UARTs and the LCD during the wait.
        config_started = Time_Now();       // Start the retry delay from this failure.
        strcpy(display_line[0], "WiFi Retry"); // Show recovery rather than a terminal error.
    } else {
        config_state = CONFIG_FAILED;      // Stop on exhausted retries, timeout, or another setup failure.
        strcpy(display_line[0], "WiFi Error"); // Report that automatic setup did not finish.
    }
    display_changed = TRUE;                // Request an LCD refresh for the new status.
}

void IOT_Transport_Fault(void) {
    IOT_Packets_Abort();                  // Reject incomplete or queued network input after loss of framing.
    Commands_Abort();                    // Invalidate queued movements and partial command lines too.
    config_length = 0;                   // Do not combine stale response text with new bytes.
    config_overflow = FALSE;
    Auto_Config_Failure(CONFIG_ERROR_TRANSPORT); // Never retry a join on a corrupted UART stream.
}

// Send one keepalive after five seconds without a ping or manual AT traffic.
static void Service_Ping(void) {
    unsigned long now = Time_Now();

    if (now - ping_last_activity < IOT_PING_INTERVAL_MS) return;
    ping_pending = FALSE;                 // Release a missing response by the next scheduled interval.
    if (pc_line_open || usb_rx_rd != usb_rx_wr || iot_rx_rd != iot_rx_wr) return;
    if (UCA0_Transmit_Message("AT+PING=\"" IOT_PING_HOST "\"\r\n")) {
        ping_last_activity = now;         // Restart the interval only after the UART accepts the full command.
        ping_pending = TRUE;             // Wait in foreground passes while TCP and motor work continue.
        iot_pings_sent++;
    }
}

// Called once per main-loop pass through the serial bridge; never waits for hardware.
void IOT_Process(void) {
    Commands_Process();                  // Expire incomplete command lines without waiting on any client.
    IOT_Packets_Process();               // Detect a frame that stopped arriving without blocking other work.
    if (iot_packet_errors != 0 && config_error != CONFIG_ERROR_TRANSPORT) {
        IOT_Transport_Fault();           // Make framing failure visible and require a fresh startup.
    }
    if (IOT_Packets_Read((unsigned char *)iot_last_message, IOT_PAYLOAD_MAX,
                         &iot_last_message_length, &iot_last_link)) {
        iot_last_message[iot_last_message_length] = '\0'; // Add a diagnostic terminator outside the binary payload.
        iot_messages_seen++;             // Retain diagnostic copies; command assembly receives the live stream separately.
    }
    if (config_state == CONFIG_DONE) {
        Service_Ping();                     // Keep the Wi-Fi link active during idle or autonomous operation.
        return;
    }
    if (config_state == CONFIG_FAILED) return; // Suspend pings when Wi-Fi setup or the link failed.

    if (config_state == CONFIG_RETRY_WAIT) {
        if (Time_Now() - config_started >= CONFIG_RETRY_DELAY_MS + CONFIG_TIMEOUT_MS) {
            Auto_Config_Failure(CONFIG_ERROR_TIMEOUT); // Bound the wait if UART activity never clears.
        } else if (Time_Now() - config_started >= CONFIG_RETRY_DELAY_MS &&
                   !UCA0_Serial_Busy() && iot_rx_rd == iot_rx_wr) {
            config_state = CONFIG_SEND;    // Retry the same join after pending UART activity has cleared.
            config_started = Time_Now();   // Start a fresh deadline for queueing the command.
        }
        return;                            // Never spin here waiting for the retry deadline.
    }

    if (config_state == CONFIG_WAIT_READY &&
        Time_Now() - config_started >= CONFIG_BOOT_GRACE_MS) { // Stop relying solely on the startup announcement.
        config_state = CONFIG_SEND;      // Try the first command, AT, to actively check communication.
        config_started = Time_Now();     // Give the new stage its own timeout period.
    }

    if (Time_Now() - config_started >= CONFIG_TIMEOUT_MS) {
        Auto_Config_Failure(CONFIG_ERROR_TIMEOUT); // Distinguish silence from an explicit command rejection.
        return;
    }

    if (config_state == CONFIG_SEND) {
        if (UCA0_Transmit_Message(config_commands[config_index])) {
            config_state = CONFIG_WAIT_OK;  // The command was queued; now await its response.
            config_started = Time_Now();    // Start the response timeout.
        }
    }
}


// Interpret only the response lines needed to advance automatic setup.
static void Auto_Config_Line(void) {
    if (config_line[0] >= '0' && config_line[0] <= '4' && config_line[1] == ',' &&
        (strcmp(&config_line[2], "CONNECT") == 0 || strcmp(&config_line[2], "CLOSED") == 0)) {
        Commands_Reset_Link(config_line[0] - '0'); // A reused client ID must never inherit the old client's partial command.
    }
    if (config_state == CONFIG_DONE && strcmp(config_line, "WIFI DISCONNECT") == 0) {
        Commands_Abort();                // Do not retain pending movement requests after the Wi-Fi link disappears.
        config_state = CONFIG_FAILED;
        config_error = CONFIG_ERROR_LINK;
        strcpy(display_line[0], "WiFi Lost "); // Display actual link loss instead of keeping a stale ready indication.
        display_changed = TRUE;
    }
    if (strncmp(config_line, "+CIFSR:STAIP,", 13) == 0) {
        network_ip_valid = Copy_Quoted_Field(config_line, network_ip, NETWORK_IP_SIZE); // Capture the station IP.
    } else if (strncmp(config_line, "+CWJAP:\"", 8) == 0) {
        network_ssid_valid = Copy_Quoted_Field(config_line, network_ssid, NETWORK_SSID_SIZE); // Capture the joined SSID.
    }
    if (config_state == CONFIG_WAIT_READY) {
        if (strcmp(config_line, "ready") == 0) {
            config_state = CONFIG_SEND;     // The ESP32 has booted and can accept commands.
            config_started = Time_Now();    // Start timing the next stage.
        }
        return;
    }

    if (config_state == CONFIG_DONE && ping_pending) {
        if (strcmp(config_line, "OK") == 0) {
            ping_pending = FALSE;           // The ping succeeded without changing Wi-Fi or TCP state.
            iot_pings_ok++;
        } else if (strcmp(config_line, "ERROR") == 0 || strcmp(config_line, "FAIL") == 0) {
            ping_pending = FALSE;           // An unanswered ping does not invalidate the local Wi-Fi link.
        }
    }
    if (config_state != CONFIG_WAIT_OK) {
        return;                             // Only startup responses can advance the setup table.
    }

    if (config_index == CONFIG_JOIN_INDEX && strncmp(config_line, "+CWJAP:", 7) == 0) {
        if (config_line[7] >= '1' && config_line[7] <= '4') {
            config_join_error = config_line[7] - '0'; // Save the module's numeric explanation for the join failure.
        }
    }

    if (strcmp(config_line, "OK") == 0) {
        config_index++;                     // Advance only after the current command succeeds.
        config_started = Time_Now();

        if (config_index < CONFIG_COMMAND_COUNT) {
            config_state = CONFIG_SEND;     // More commands remain.
        } else {
            if (Show_Network_Info(FALSE)) {
                config_state = CONFIG_DONE;            // Finish only after usable network information is displayed.
                ping_last_activity = config_started;   // Schedule the first ping five seconds after successful setup.
            } else {
                Auto_Config_Failure(CONFIG_ERROR_DATA); // Record missing or malformed display information.
            }
        }
    } else if (strcmp(config_line, "ERROR") == 0) {
        Auto_Config_Failure(CONFIG_ERROR_RESPONSE); // Retry a rejected join when attempts remain.
    } else if (strcmp(config_line, "FAIL") == 0) {
        Auto_Config_Failure(CONFIG_ERROR_FAIL);     // Keep FAIL separate from ERROR in the diagnostics.
    }
}

// Inspect one byte supplied by the bridge; this module never consumes the UART receive ring itself.
static void Process_Status_Byte(unsigned char character) {
    if (character == '\r') {
        return;                             // Use LF as the line boundary and ignore CR.
    }

    if (character == '\n') {
        if (!config_overflow && config_length != 0) {
            config_line[config_length] = '\0'; // Terminate the assembled C string.
            Auto_Config_Line();             // Interpret this completed response line.
        }

        config_length = 0;                  // Prepare to collect the next line.
        config_overflow = FALSE;            // Recover even if the previous line was too long.
        return;
    }

    if (config_length < CONFIG_LINE_SIZE - 1) {
        config_line[config_length++] = character; // Store the byte while preserving room for NUL.
    } else {
        config_overflow = TRUE;             // Reject an overlong line rather than writing past the array.
    }
}

// The framing layer diverts TCP payload away from the AT-response line parser.
void IOT_Receive_Byte(unsigned char character) {
    IOT_Packets_Receive(character);       // This remains the bridge's single entry point for ESP32 bytes.
}

static void Process_Payload_Byte(unsigned char link, unsigned char character) {
    if (config_state == CONFIG_DONE) {
        Commands_Receive_Byte(link, character); // Keep assembling this client's line across any number of TCP chunks.
    } else {
        Commands_Reset_Link(link);       // Do not accept movements while startup is incomplete or has failed.
    }
}

void IOT_Init(void) {
    Commands_Init();                     // Start without stale partial lines or queued movement requests.
    IOT_Packets_Init(Process_Status_Byte, Process_Payload_Byte); // Route AT responses and TCP payload through separate consumers.
    iot_last_message[0] = '\0';           // Clear diagnostic output from any previous session.
    iot_last_message_length = 0;
    iot_last_link = 0;
    iot_messages_seen = 0;

    config_state = CONFIG_WAIT_READY;           // Start by waiting for the ESP32 to boot.
    config_index = 0;                           // Begin with AT, the first command in the table.
    config_length = 0;                          // Start with an empty response line.
    config_overflow = FALSE;                    // No response-line overflow has occurred.
    config_started = Time_Now();                // Start the startup timeout.
    config_join_retries = 0;                    // Start with the initial attempt and no retries used.
    ping_last_activity = config_started;
    ping_pending = FALSE;
    pc_line_open = FALSE;
    iot_pings_sent = iot_pings_ok = 0;           // Clear keepalive diagnostics at startup.
    config_error = 0;                           // No setup failure has occurred during this startup.
    config_join_error = 0;                      // No numeric join failure has been reported yet.
    network_ssid[0] = '\0';                     // Begin without a saved network name.
    network_ip[0] = '\0';                       // Begin without a saved IP address.
    network_ssid_valid = FALSE;                 // Require a fresh SSID response during this startup.
    network_ip_valid = FALSE;                   // Require a fresh IP response during this startup.

    strcpy(display_line[0], "WiFi Setup");      // Indicate that automatic configuration is running.
    strcpy(display_line[1], "          ");      // Clear LCD line 2 instead of leaving this call inside a comment.
    strcpy(display_line[2], " 115,200  ");      // Show the initial UART baud rate on line 3.
    strcpy(display_line[3], "          ");      // Clear LCD line 4.
    display_changed = TRUE;                     // Indicate that the row contents have changed.
    update_display = TRUE;                      // Request that the display be refreshed.
}

// Keep ESP32 ownership inside this module while automatic configuration is active.
unsigned char IOT_PC_Available(void) {
    return config_state == CONFIG_FAILED || (config_state == CONFIG_DONE && !ping_pending);
}

// Delay the next ping after forwarding a byte of a manual AT command from the PC.
void IOT_PC_Byte_Sent(unsigned char character) {
    pc_line_open = character != '\n';       // The ESP32 command line ends with CRLF.
    ping_last_activity = Time_Now();
}

unsigned char IOT_Ready(void) {
    return config_state == CONFIG_DONE; // Manual diagnostics after failure must not enable movement.
}

void IOT_Restore_Display(void) {
    if (IOT_Ready()) Show_Network_Info(FALSE); // Preserve an existing WiFi Error/Lost message when the link is unavailable.
}

// Keep the cached IP visible during both driving modes.
void IOT_Show_Course_IP(void) {
    Show_Network_Info(TRUE);
}

// Restore network status after the calibration UI has finished using the LCD.
void IOT_Show_Setup_Status(void) {
    const char *label = "WiFi Setup";
    if (config_state == CONFIG_RETRY_WAIT) label = "WiFi Retry";
    else if (config_state == CONFIG_FAILED)
        label = config_error == CONFIG_ERROR_LINK ? "WiFi Lost " : "WiFi Error";
    Center_LCD_Row(0, label);
    Center_LCD_Row(1, "");
    Center_LCD_Row(2, "");
    Center_LCD_Row(3, "");
    display_changed = TRUE;
}
