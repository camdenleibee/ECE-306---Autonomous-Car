// ADC readings cycle through left A2, right A3, thumbwheel A5, and supply monitor A10.
// The interrupt stores each result and starts the next conversion; main reads the saved values.

#include "msp430.h"
#include "Include/macros.h"
#include "Include/ports.h"

extern volatile unsigned int ADC_Thumb;
extern volatile unsigned int ADC_Channel; // Will be used later for multiple sensors
// Latest published raw 12-bit left detector measurement.
volatile unsigned int ADC_Left_Detect;
// Latest published raw 12-bit right detector measurement.
volatile unsigned int ADC_Right_Detect;
// Increment once per published detector pair; used as a freshness version, not elapsed time.
volatile unsigned int ADC_Detector_Updates = 0;
// Hold A2 until A3 arrives so foreground sees a matched left/right publication.
static unsigned int pending_left;
volatile unsigned int ADC_Motor_Supply;
volatile unsigned char ADC_Motor_Ready = FALSE;


// Configure single conversions and start the first left-detector reading.
// Configure the ADC scan; its ISR publishes detector pairs while foreground code remains nonblocking.
void Init_ADC(void) {
//------------------------------------------------------------------------------
// Function: Init_ADC
// Description: Initializes the Analog-to-Digital Converter. Configures the
//              clock, sample-and-hold time, 12-bit resolution, and target channels.
//------------------------------------------------------------------------------

    // P2.1 enables the switched voltage dividers, including V_DAC on P5.2/A10.
    P2OUT |= CHECK_BAT;
    ADC_Channel = 0;
    ADC_Motor_Ready = FALSE;

    // ADCCTL0 Register
    ADCCTL0 = 0;                     // Reset
    ADCCTL0 |= ADCSHT_2;             // 16 ADC clocks
    ADCCTL0 |= ADCMSC;               // MSC
    ADCCTL0 |= ADCON;                // ADC ON

    // ADCCTL1 Register
    ADCCTL1 = 0;                     // Reset
    ADCCTL1 |= ADCSHS_0;             // 00b ADCSC bit
    ADCCTL1 |= ADCSHP;               // ADC sample-and-hold SAMPCON signal from sampling timer
    ADCCTL1 &= ~ADCISSH;             // ADC invert signal sample-and-hold
    ADCCTL1 |= ADCDIV_0;             // ADC clock divider: 000b = Divide by 1
    ADCCTL1 |= ADCSSEL_0;            // ADC clock MODCLK
    ADCCTL1 |= ADCCONSEQ_0;          // Single-channel single-conversion

    // ADCCTL2 Register
    ADCCTL2 = 0;                     // Reset
    ADCCTL2 |= ADCPDIV0;             // Pre-divide by 1
    ADCCTL2 |= ADCRES_2;             // 12 bit resolution
    ADCCTL2 &= ~ADCDF;               // Binary unsigned format
    ADCCTL2 &= ~ADCSR;               // ADC buffer supports up to 200 ksps

    // ADCMCTL0 Register
    ADCMCTL0 = ADCSREF_0 | ADCINCH_2; // AVCC/AVSS reference, begin with left detector

    ADCIE |= ADCIE0;                 // Enable ADC conversion complete interrupt
    ADCCTL0 |= ADCENC;               // ADC enable conversion
    ADCCTL0 |= ADCSC;                // ADC start conversion
}

#pragma vector = ADC_VECTOR
// Save the completed reading, select the next input, and restart conversion.
__interrupt void ADC_ISR(void) {
//------------------------------------------------------------------------------
// Function: ADC_ISR
// Description: Hardware interrupt service routine for the ADC. Triggers when
//              a conversion completes, stores the result, and starts the next sample.
//-------------------------------------------------------------------------------
    switch (__even_in_range(ADCIV, ADCIV_ADCIFG)) {
        case ADCIV_NONE:
            break;
        case ADCIV_ADCOVIFG:                 // When a conversion result is written to ADCMEM0
                                             // before its previous conversion result was read
            break;
        case ADCIV_ADCTOVIFG:                // ADC conversion-time overflow
            break;
        case ADCIV_ADCHIIFG:                 // Window comparator high interrupt flag
            break;
        case ADCIV_ADCLOIFG:                 // Window comparator low interrupt flag
            break;
        case ADCIV_ADCINIFG:                 // Window comparator in-range interrupt flag
            break;
        case ADCIV_ADCIFG:                   // ADCMEM0 memory register with the conversion result
            ADCCTL0 &= ~ADCENC;              // Disable ENC bit to allow channel changes

            // ADC_Channel identifies the result just received, not the next input.
            switch (ADC_Channel++) {
                case 0x00:
                    // Keep the left result private until the adjacent right conversion is available.
                    pending_left = ADCMEM0;
                    ADCMCTL0 &= ~ADCINCH_15;
                    ADCMCTL0 |= ADCINCH_3;     // Enable next channel A3
                    break;
                case 0x01:
                    ADC_Left_Detect = pending_left;
                    ADC_Right_Detect = ADCMEM0;// Store Channel A3 (Right Detector)
                    // Publish a new-pair version only after BOTH detector values have been stored.
                    ADC_Detector_Updates++;
                    ADCMCTL0 &= ~ADCINCH_15;
                    ADCMCTL0 |= ADCINCH_5;     // Enable next channel A5
                    break;
                case 0x02:
                    ADC_Thumb = ADCMEM0;       // Store Channel A5 (Thumb Wheel)
                    ADCMCTL0 &= ~ADCINCH_15;
                    ADCMCTL0 |= ADCINCH_10;    // P5.2 converter-supply divider
                    break;
                case 0x03:
                    ADC_Motor_Supply = ADCMEM0;
                    ADC_Motor_Ready = TRUE;
                    ADCMCTL0 &= ~ADCINCH_15;
                    ADCMCTL0 |= ADCINCH_2;     // Enable first channel A2
                    ADC_Channel = 0;           // Reset sequence state back to beginning
                    break;
                default:
                    ADC_Channel = 0;
                    ADCMCTL0 &= ~ADCINCH_15;
                    ADCMCTL0 |= ADCINCH_2;
                    break;
            }

            ADCCTL0 |= ADCENC;               // Re-enable Conversions
            // Schedule the next conversion; no foreground polling loop is needed.
            ADCCTL0 |= ADCSC;                // Start next sample
            break;
    }
}




