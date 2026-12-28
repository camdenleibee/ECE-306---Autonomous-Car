// Selects GPIO, analog, and peripheral functions for each physical pin.
// P6.0-P6.4 use Timer B3 channels 1-5; P3.5 uses SAC3 analog output.
// Pin selection and peripheral initialization are both required for an output to work.


#include "msp430.h"
#include <string.h>
#include "Include/macros.h"
#include "Include/functions.h"
#include "Include/ports.h"
#include "Include/LCD.h"


// Function prototypes
void Init_Port_1(void);
void Init_Port_2(void);
void Init_Port_3(void);
void Init_Port_4(void);
void Init_Port_5(void);
void Init_Port_6(void);


//------------------------------------
// Configure every port once; timer and DAC setup follow separately.
void Init_Ports(void) {
    Init_Port_1();
    Init_Port_2();
    Init_Port_3();
    Init_Port_4();
    Init_Port_5();
    Init_Port_6();
}



//------------------------------------------------------------------------------
// Port 1
//------------------------------------------------------------------------------
// Configure detector/thumbwheel analog inputs, UART pins, and the red LED.
void Init_Port_1(void) {

    P1DIR  = 0x00;                            // Initialize all Port 1 pins as Inputs
    P1OUT  = 0x00;                            // Initialize all Port 1 outputs to Low

    // P1.0 RED_LED
    P1SEL0 &= ~RED_LED;                       // RED_LED GPIO operation
    P1SEL1 &= ~RED_LED;                       // RED_LED GPIO operation
    P1OUT  |=  RED_LED;                       // Initial Value = High
    P1DIR  |=  RED_LED;                       // Direction = output

    // P1.1 V_A1_SEEED
    P1SELC |= V_A1_SEEED;                     // ADC input for V_A1_SEEED

    // P1.2 V_DETECT_L
    P1SEL0 |= V_DETECT_L;
    P1SEL1 |= V_DETECT_L;

    // P1.3 V_DETECT_R
    P1SEL0 |= V_DETECT_R;
    P1SEL1 |= V_DETECT_R;

    // P1.4 A4_SEEED
    P1SELC |= A4_SEEED;                       // ADC input for A4_SEEED

    // P1.5 V_THUMB
    P1SELC |= V_THUMB;                        // ADC input for V_THUMB

    // P1.6 UCA0RXD
    P1SEL0 |=  UCA0RXD;                       // USCI_A0 UART operation
    P1SEL1 &= ~UCA0RXD;                       // USCI_A0 UART operation

    // P1.7 UCA0TXD
    P1SEL0 |=  UCA0TXD;                       // USCI_A0 UART operation
    P1SEL1 &= ~UCA0TXD;                       // USCI_A0 UART operation
}


// Port 2
//------------------------------------------------------------------------------
// Configure the IR emitter, SW2, DAC converter enable, and crystal pins.
void Init_Port_2(void) {

    P2DIR  = 0x00;                            // Initialize all Port 2 pins as Inputs
    P2OUT  = 0x00;                            // Initialize all Port 2 outputs to Low

    // P2.0 SLOW_CLK
    P2SEL0 &= ~SLOW_CLK;                      // SLOW_CLK GPIO operation
    P2SEL1 &= ~SLOW_CLK;                      // SLOW_CLK GPIO operation
    P2DIR  &= ~SLOW_CLK;                      // Direction = input

    // P2.1 CHECK_BAT
    P2SEL0 &= ~CHECK_BAT;                     // CHECK_BAT GPIO operation
    P2SEL1 &= ~CHECK_BAT;                     // CHECK_BAT GPIO operation
    P2OUT  &= ~CHECK_BAT;                     // Initial Value = Low / Off
    P2DIR  |=  CHECK_BAT;                     // Output enables voltage-monitor divider switches

    // P2.2 IR_LED
    P2SEL0 &= ~IR_LED;                        // IR_LED GPIO operation
    P2SEL1 &= ~IR_LED;                        // IR_LED GPIO operation
    P2OUT  &= ~IR_LED;                        // Hold the active-high emitter off at boot.
    P2DIR  |=  IR_LED;                        // Direction = Output

    // P2.3 SW2 - input with pull-up
    P2SEL0 &= ~SW2;                           // SW2 GPIO operation
    P2SEL1 &= ~SW2;                           // SW2 GPIO operation
    P2OUT  |=  SW2;                           // Configure pullup resistor
    P2DIR  &= ~SW2;                           // Direction = Input
    P2REN  |=  SW2;                           // Enable pullup resistor
    P2IES  |=  SW2;                           // Set Interrupt Edge Select to Button Press (High to Low)
    P2IFG  &= ~SW2;                           // Clear Interrupt Flag
    P2IE   |=  SW2;                           // Locally enable the Port 2 interrupt for SW2

    // P2.4 IOT_RUN_RED
    P2SEL0 &= ~IOT_RUN_CPU;                   // IOT_RUN_CPU GPIO operation
    P2SEL1 &= ~IOT_RUN_CPU;                   // IOT_RUN_CPU GPIO operation
    P2OUT  &= ~IOT_RUN_CPU;                   // Initial Value = Low / Off
    P2DIR  |=  IOT_RUN_CPU;                   // Direction = Output

    // P2.5 DAC_ENB
    P2SEL0 &= ~DAC_ENB;                       // DAC_ENB GPIO operation
    P2SEL1 &= ~DAC_ENB;                       // DAC_ENB GPIO operation
    P2OUT  &= ~DAC_ENB;                       // Initial Value = Low / Off
    P2DIR  |=  DAC_ENB;                       // Direction = output

    // P2.6 LFXOUT
    P2SEL0 &= ~LFXOUT;                        // LFXOUT operation
    P2SEL1 |=  LFXOUT;                        // LFXOUT operation

    // P2.7 LFXIN
    P2SEL0 &= ~LFXIN;                         // LFXIN operation
    P2SEL1 |=  LFXIN;                         // LFXIN operation
}


// Port 3
//------------------------------------------------------------------------------
// Configure the probe, SAC3 DAC output, and remaining board-control signals.
void Init_Port_3(void) {

    P3DIR  = 0x00;                            // Initialize all Port 3 pins as Inputs
    P3OUT  = 0x00;                            // Initialize all Port 3 outputs to Low

    // P3.0 TEST_PROBE - output
    P3SEL0 &= ~TEST_PROBE;                    // TEST_PROBE GPIO operation
    P3SEL1 &= ~TEST_PROBE;                    // TEST_PROBE GPIO operation
    P3OUT  &= ~TEST_PROBE;                    // Initial Value = Low / Off
    P3DIR  |=  TEST_PROBE;                    // Direction = output

    // P3.1 DAC_CNTL_2
    P3SEL0 &= ~OA2O;                          // OA2O GPIO operation
    P3SEL1 &= ~OA2O;                          // OA2O GPIO operation
    P3OUT  &= ~OA2O;                          // Initial Value = Low / Off
    P3DIR  &= ~OA2O;                          // Direction = input

    // P3.2 OA2-
    P3SEL0 &= ~OA2N;                          // OA2N GPIO operation
    P3SEL1 &= ~OA2N;                          // OA2N GPIO operation
    P3OUT  &= ~OA2N;                          // Initial Value = Low / Off
    P3DIR  &= ~OA2N;                          // Direction = input

    // P3.3 OA2+
    P3SEL0 &= ~OA2P;                          // OA2P GPIO operation
    P3SEL1 &= ~OA2P;                          // OA2P GPIO operation
    P3OUT  &= ~OA2P;                          // Initial Value = Low / Off
    P3DIR  &= ~OA2P;                          // Direction = input

    // P3.4 SMCLK
    P3SEL0 &= ~SMCLK_OUT;                     // SMCLK_OUT GPIO operation
    P3SEL1 &= ~SMCLK_OUT;                     // SMCLK_OUT GPIO operation
    P3OUT  &= ~SMCLK_OUT;                     // Initial Value = Low / Off
    P3DIR  &= ~SMCLK_OUT;                     // Direction = input

    // P3.5 DAC_CNTL_3
    P3SEL0 |=  DAC_CNTL;                      // DAC_CNTL SAC3 analog operation
    P3SEL1 |=  DAC_CNTL;                      // DAC_CNTL SAC3 analog operation
    P3OUT  &= ~DAC_CNTL;                      // Initial Value = Low / Off
    P3DIR  &= ~DAC_CNTL;                      // Direction = input

    // P3.6 IOT_LINK_GRN
    P3SEL0 &= ~IOT_LINK_GRN;                  // IOT_LINK_GRN GPIO operation
    P3SEL1 &= ~IOT_LINK_GRN;                  // IOT_LINK_GRN GPIO operation
    P3OUT  &= ~IOT_LINK_GRN;                  // Initial Value = Low / Off
    P3DIR  |=  IOT_LINK_GRN;                  // Direction = Output

    // P3.7 IOT_EN
    P3SEL0 &= ~IOT_EN;                        // IOT_EN GPIO operation
    P3SEL1 &= ~IOT_EN;                        // IOT_EN GPIO operation
    P3OUT  &= ~IOT_EN;                        // Initial Value = Low / Off
    P3DIR  |=  IOT_EN;                        // Direction = Output

}


// Port 4
//------------------------------------------------------------------------------
// Configure the LCD interface, UART pins, and SW1 input interrupt.
void Init_Port_4(void) {

    P4OUT  = 0x00;                            // Initialize all Port 4 outputs to Low
    P4DIR  = 0x00;                            // Initialize all Port 4 pins as Inputs

    // P4.0 RESET_LCD
    P4SEL0 &= ~RESET_LCD;                     // RESET_LCD GPIO operation
    P4SEL1 &= ~RESET_LCD;                     // RESET_LCD GPIO operation
    P4OUT  &= ~RESET_LCD;                     // Initial Value = Low / Off
    P4DIR  |=  RESET_LCD;                     // Direction = output

    // P4.1 SW1
    P4SEL0 &= ~SW1;                           // SW1 GPIO operation
    P4SEL1 &= ~SW1;                           // SW1 GPIO operation
    P4OUT  |=  SW1;                           // Configure pullup resistor
    P4DIR  &= ~SW1;                           // Direction = input
    P4REN  |=  SW1;                           // Enable pullup resistor
    P4IES  |=  SW1;                           // Set Interrupt Edge Select to Button Press (High to Low)
    P4IFG  &= ~SW1;                           // Clear Interrupt Flag
    P4IE   |=  SW1;                           // Locally enable the Port 4 interrupt for SW1

    // P4.2 UCA1RXD
    P4SEL0 |=  UCA1RXD;                       // USCI_A1 UART operation
    P4SEL1 &= ~UCA1RXD;                       // USCI_A1 UART operation

    // P4.3 UCA1TXD
    P4SEL0 |=  UCA1TXD;                       // USCI_A1 UART operation
    P4SEL1 &= ~UCA1TXD;                       // USCI_A1 UART operation

    // P4.4 LCD Chip Select
    P4SEL0 &= ~UCB1_CS_LCD;                   // UCB1_CS_LCD GPIO operation
    P4SEL1 &= ~UCB1_CS_LCD;                   // UCB1_CS_LCD GPIO operation
    P4OUT  |=  UCB1_CS_LCD;                   // Initial Value = High
    P4DIR  |=  UCB1_CS_LCD;                   // Direction = output

    // P4.5-P4.7 SPI
    P4SEL0 |=  UCB1CLK;                       // UCB1CLK SPI BUS operation
    P4SEL1 &= ~UCB1CLK;                       // UCB1CLK SPI BUS operation

    P4SEL0 |=  UCB1SIMO;                      // UCB1SIMO SPI BUS operation
    P4SEL1 &= ~UCB1SIMO;                      // UCB1SIMO SPI BUS operation

    P4SEL0 |=  UCB1SOMI;                      // UCB1SOMI SPI BUS operation
    P4SEL1 &= ~UCB1SOMI;                      // UCB1SOMI SPI BUS operation

}


// Port 5\
//------------------------------------------------------------------------------
// Select analog voltage-monitor inputs and configure the remaining board pins.
void Init_Port_5(void) {

    P5DIR  = 0x00;                            // Initialize all Port 5 pins as Inputs
    P5OUT  = 0x00;                            // Initialize all Port 5 outputs to Low

    // 5.0 V_BAT
    P5SELC |= V_BAT;                         // ADC input for V_BAT

    // P5.1 V_5_0
    P5SELC |= V_5_0;                        // ADC input for V_BAT

    // P5.2 V_DAC
    P5SELC |= V_DAC;                        // ADC input for V_DAC

    //P5.3 V_3_3
    P5SELC |= V_3_3;                        // ADC input for V_3_3

    // P5.4 IOT_BOOT
    P5SEL0 &= ~IOT_BOOT;                      // IOT_BOOT GPIO operation
    P5SEL1 &= ~IOT_BOOT;                      // IOT_BOOT GPIO operation
    P5OUT  |= IOT_BOOT;                       // Set output value inactive
    P5DIR  |= IOT_BOOT;                       // Direction = output

    // P5.5-P5.7 unused - inputs
    P5DIR  &= ~(BIT5 | BIT6 | BIT7);          // Direction = input

}

// Port 6
//------------------------------------------------------------------------------
// Route the backlight and four motor signals to Timer B3 outputs.
void Init_Port_6(void) {

    P6DIR  = 0x00;                            // Initialize all Port 6 pins as Inputs
    P6OUT  = 0x00;                            // Initialize all Port 6 outputs to Low
    // P6.0 LCD_BACKLITE
    P6SEL0 |=  LCD_BACKLITE;                  // Select Timer B3.1 operation
    P6SEL1 &= ~LCD_BACKLITE;                  // Select Timer B3.1 operation
    P6OUT  &= ~LCD_BACKLITE;                  // GPIO output latch initially Low
    P6DIR  |=  LCD_BACKLITE;                  // Direction = output

    // P6.1 R_FORWARD
    P6SEL0 |=  R_FORWARD;                     // Select Timer B3.2 operation
    P6SEL1 &= ~R_FORWARD;                     // Select Timer B3.2 operation
    P6OUT  &= ~R_FORWARD;                     // GPIO output latch initially Low
    P6DIR  |=  R_FORWARD;                     // Direction = output

    // P6.2 R_REVERSE
    P6SEL0 |=  R_REVERSE;                     // Select Timer B3.3 operation
    P6SEL1 &= ~R_REVERSE;                     // Select Timer B3.3 operation
    P6OUT  &= ~R_REVERSE;                     // GPIO output latch initially Low
    P6DIR  |=  R_REVERSE;                     // Direction = output

    // P6.3 L_FORWARD
    P6SEL0 |=  L_FORWARD;                     // Select Timer B3.4 operation
    P6SEL1 &= ~L_FORWARD;                     // Select Timer B3.4 operation
    P6OUT  &= ~L_FORWARD;                     // GPIO output latch initially Low
    P6DIR  |=  L_FORWARD;                     // Direction = output

    // P6.4 L_REVERSE
    P6SEL0 |=  L_REVERSE;                     // Select Timer B3.5 operation
    P6SEL1 &= ~L_REVERSE;                     // Select Timer B3.5 operation
    P6OUT  &= ~L_REVERSE;                     // GPIO output latch initially Low
    P6DIR  |=  L_REVERSE;                     // Direction = output
    
    // P6.5 unused - input
    P6SEL0 &= ~P6_5;                          // P6_5 GPIO operation
    P6SEL1 &= ~P6_5;                          // P6_5 GPIO operation
    P6DIR  &= ~P6_5;                          // Direction = input

    // P6.6 GREEN LED
    P6SEL0 &= ~GRN_LED;                       // GRN_LED GPIO operation
    P6SEL1 &= ~GRN_LED;                       // GRN_LED GPIO operation
    P6OUT  &= ~GRN_LED;                       // Initial Value = Low / Off
    P6DIR  |=  GRN_LED;                       // Direction = output

    // P6.7 Unused Input
    P6SEL0 &= ~UNUSED_PIN_67;                 // Unused Pin GPIO operation
    P6SEL1 &= ~UNUSED_PIN_67;                 // Unused Pin GPIO operation
    P6DIR  &= ~UNUSED_PIN_67;                 // Direction = input


  }

