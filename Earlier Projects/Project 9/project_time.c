#include "msp430.h"
#include "Include/project_time.h"

// 32-bit software clock advanced by 10 in B1 ISR; this is not the hardware PWM counter.
volatile unsigned long project_ms = 0;

// Take an atomic 32-bit millisecond snapshot on a 16-bit MCU; volatile alone is not sufficient.
unsigned long Time_Now(void) {
    unsigned int saved = __get_SR_register();
    unsigned long now;

    // Mask interrupts briefly so shared multi-part data cannot change halfway through this operation.
    __disable_interrupt();
    now = project_ms;
    // Restore only the previous interrupt-enable state; do not accidentally enable nesting inside an ISR.
    __bis_SR_register(saved & GIE);
    return now;
}
