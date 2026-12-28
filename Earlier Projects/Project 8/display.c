//------------------------------------------------------------------------------
// File Name: display.c
// Description: Sends changed status and command rows to the LCD from the foreground.
//              Timer B0 requests a refresh every 200 ms.
// Author: Camden Leibee
// Date: October 30, 2026
//------------------------------------------------------------------------------
#include "msp430.h"
#include "Include/macros.h"
#include "Include/functions.h"

extern volatile unsigned char update_display;
extern volatile unsigned char display_changed;

void Display_Process(void) {
    if (!update_display) return;
    update_display = FALSE;
    if (display_changed) {
        display_changed = FALSE;
        Display_Update(0, 0, 0, 0);
    }
}
