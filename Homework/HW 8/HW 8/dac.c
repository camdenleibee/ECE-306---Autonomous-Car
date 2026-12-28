#include "msp430.h"
#include "Include/macros.h"
#include "Include/ports.h"

#if (DAC_Begin > 4095) || (DAC_Adjust > DAC_Begin) || (DAC_Limit > DAC_Adjust) || (DAC_Limit < 0) || (DAC_Step <= 0)
#error Invalid fixed DAC supply settings
#endif

// Software copy of the 12-bit DAC command currently written to SAC3DAT.
volatile unsigned int DAC_data = DAC_Begin;
// Ramp-complete flag, not feedback proving the motor supply reached a measured voltage.
volatile unsigned char DAC_ready = FALSE;



// Prepare the analog DAC output before enabling the converter; B0 owns overflow interrupt setup.
void Init_DAC(void) {
    P2OUT &= ~DAC_ENB;
    DAC_ready = FALSE;

    // Use VCC reference and load the DAC output from data writes.
    SAC3DAC = DACSREF_0 | DACLSEL_0;
    SAC3OA = NMUXEN | PMUXEN | PSEL_1 | NSEL_1 | OAPM;
    // Route SAC3's DAC through its analog output path rather than a GPIO output.
    SAC3PGA = MSEL_1;
    DAC_data = DAC_Begin;
    // Copy the software DAC command into the hardware DAC data register.
    SAC3DAT = DAC_data;
    SAC3OA |= SACEN | OAEN;
    SAC3DAC |= DACEN;
    P2OUT |= DAC_ENB;
    P1OUT |= RED_LED;
}

// One B0 overflow performs one bounded DAC-code step; DAC_ready means commanded, not measured, voltage.
void DAC_Ramp_Process(void) {
    if (DAC_ready) { TB0CTL &= ~TBIE; return; }
    if (DAC_data > DAC_Adjust && DAC_data - DAC_Adjust > DAC_Step) {
        DAC_data -= DAC_Step;
    } else {
        DAC_data = DAC_Adjust;
        DAC_ready = TRUE;
        // This bit gates the B0 overflow interrupt used by the ramp, not CCR0's separate 50 ms interrupt.
        TB0CTL &= ~TBIE;
        P1OUT &= ~RED_LED;
    }
    // Copy the software DAC command into the hardware DAC data register.
    SAC3DAT = DAC_data;
}
