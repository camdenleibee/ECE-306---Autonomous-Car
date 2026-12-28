//------------------------------------------------------------------------------
// File Name: adc.c
// Description: Sample one matched A2/A3 detector pair per 10 ms control tick while IR sensing is in use.
// Author: Camden Leibee
// Date: October 30, 2026
//------------------------------------------------------------------------------

#include "msp430.h"
#include "Include/macros.h"
#include "Include/sensors.h"

volatile unsigned int ADC_Left_Detect;      // Published left sample from P1.2/A2.
volatile unsigned int ADC_Right_Detect;     // Published right sample from P1.3/A3.
volatile unsigned int ADC_Detector_Updates; // Increment only after publishing both samples.

static unsigned char detector_adc_enabled;  // Set by the foreground and read by the timer ISR.
static unsigned char reading_right;         // Identify the second conversion in a matched pair.
static unsigned int pending_left;           // Hold the left reading while the right conversion runs.

// Configure the ADC at boot and leave it powered down until calibration starts.
void Init_ADC(void) {
    ADCCTL0 = ADCSHT_2;                     // Select a 16-clock sample-and-hold window.
    ADCCTL1 = ADCSHP;                       // Use the sampling timer and software-triggered single conversions.
    ADCCTL2 = ADCRES_2;                     // Use unsigned 12-bit readings.
    ADCMCTL0 = ADCSREF_0 | ADCINCH_2;        // Use AVCC/AVSS and start each pair with the left detector.
    ADCIE = ADCIE0;                         // Interrupt once per completed sample.
}

// Turn the ADC on for calibration/poster use, or cancel sampling and power it down.
void Sensors_Set_Sampling(unsigned char enabled) {
    unsigned int saved = __get_SR_register(); // Preserve the caller's interrupt state.
    __disable_interrupt();                    // Keep Timer B1 and ADC ISR out during the transition.
    detector_adc_enabled = enabled;           // Publish the new sampling permission.
    if (enabled) {
        ADCCTL0 |= ADCON;                      // Bias the converter before the next tick starts a pair.
    } else {
        ADCCTL0 &= ~ADCENC;                    // Disable conversions before turning the converter off.
        ADCCTL0 &= ~ADCON;
        ADCIFG = 0;                            // Discard any unpublished result from the previous mode.
    }
    __bis_SR_register(saved & GIE);
}

// Called by Timer B1. A still-busy converter already has an outstanding pair.
void Sensors_Timer_Tick(void) {
    if (!detector_adc_enabled || (ADCCTL1 & ADCBUSY) || (ADCIFG & ADCIFG0)) return;
    ADCCTL0 &= ~ADCENC;                        // Channel selection is writable only with ENC clear.
    reading_right = FALSE;
    ADCMCTL0 = ADCSREF_0 | ADCINCH_2;           // Start with the left detector on A2.
    ADCCTL0 |= ADCENC | ADCSC;                  // The ADC ISR will schedule A3.
}

#pragma vector = ADC_VECTOR
__interrupt void ADC_ISR(void) {
    if (ADCIV != ADCIV_ADCIFG || !detector_adc_enabled) return; // Consume only conversion-complete events.
    ADCCTL0 &= ~ADCENC;                        // Allow the next detector channel to be selected.
    if (!reading_right) {
        pending_left = ADCMEM0;                // Keep the half-pair private until A3 completes.
        reading_right = TRUE;
        ADCMCTL0 = ADCSREF_0 | ADCINCH_3;
        ADCCTL0 |= ADCENC | ADCSC;              // Read the right detector immediately after the left.
    } else {
        ADC_Left_Detect = pending_left;
        ADC_Right_Detect = ADCMEM0;
        ADC_Detector_Updates++;                // Readers can now consume the matching pair.
    }
}
