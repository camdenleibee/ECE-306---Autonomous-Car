//------------------------------------------------------------------------------
// File Name: display.c
// Description: Sends changed status and command rows to the LCD from the foreground.
//              Timer B0 requests a refresh every 200 ms.
// Author: Camden Leibee
// Date: October 30, 2026
//------------------------------------------------------------------------------
#include "msp430.h"
#include <string.h>                   // Compare composed rows before sending to the LCD.
#include "Include/macros.h"
#include "Include/functions.h"
#include "Include/drive.h"

extern char display_line[4][11];       // Four fixed-width text rows shared with the other LCD writers.
extern volatile unsigned char update_display;
extern volatile unsigned char display_changed;

void Display_Process(void) {
    static char last_rows[4][11];      // Keep the previous transfer so unchanged rows cost no SPI traffic.
    if (!update_display) return;
    update_display = FALSE;               // Consume one LCD refresh request.
    Drive_Draw_Display();                 // Compose current course or calibration rows before the transfer.
    if (display_changed) {
        display_changed = FALSE;
        if (memcmp(last_rows, display_line, sizeof(last_rows)) != 0) {
            memcpy(last_rows, display_line, sizeof(last_rows));
            Display_Update(0, 0, 0, 0); // Send only after visible text changes.
        }
    }
}
