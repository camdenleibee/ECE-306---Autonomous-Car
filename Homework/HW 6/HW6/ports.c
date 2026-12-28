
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
void Init_Port_1(void) {

    P1DIR  = 0x00;                            // Initialize all Port 1 pins as Inputs
    P1OUT  = 0x00;                            // Initialize all Port 1 outputs to Low

    // P1.0 RED_LED
    P1SEL0 &= ~RED_LED;                       // RED_LED GPIO operation
    P1SEL1 &= ~RED_LED;                       // RED_LED GPIO operation
    P1OUT  |=  RED_LED;                       // Initial Value = High
    P1DIR  |=  RED_LED;                       // Direction = output

    // P1.1 A1_SEEED
    P1SEL0 &= ~V_A1_SEEED;                    // V_A1_SEEED GPIO/Analog operation
    P1SEL1 |=  V_A1_SEEED;                    // V_A1_SEEED GPIO/Analog operation
    P1OUT  &= ~V_A1_SEEED;                    // Initial Value = Low / Off
    P1DIR  &= ~V_A1_SEEED;                    // Direction = input

    // P1.2 V_DETECT_L
    P1SEL0 &= ~V_DETECT_L;                    // V_DETECT_L GPIO/Analog operation
    P1SEL1 |=  V_DETECT_L;                    // V_DETECT_L GPIO/Analog operation
    P1OUT  &= ~V_DETECT_L;                    // Initial Value = Low / Off
    P1DIR  &= ~V_DETECT_L;                    // Direction = input

    // P1.3 V_DETECT_R
    P1SEL0 &= ~V_DETECT_R;                    // V_DETECT_R GPIO/Analog operation
    P1SEL1 |=  V_DETECT_R;                    // V_DETECT_R GPIO/Analog operation
    P1OUT  &= ~V_DETECT_R;                    // Initial Value = Low / Off
    P1DIR  &= ~V_DETECT_R;                    // Direction = input

    // P1.4 A4_SEEED
    P1SEL0 &= ~A4_SEEED;                    // V_A4_SEEED GPIO/Analog operation
    P1SEL1 |=  A4_SEEED;                    // V_A4_SEEED GPIO/Analog operation
    P1OUT  &= ~A4_SEEED;                    // Initial Value = Low / Off
    P1DIR  &= ~A4_SEEED;                    // Direction = input

    // P1.5 V_THUMB
    P1SEL0 &= ~V_THUMB;                       // V_THUMB GPIO/Analog operation
    P1SEL1 |=  V_THUMB;                       // V_THUMB GPIO/Analog operation
    P1OUT  &= ~V_THUMB;                       // Initial Value = Low / Off
    P1DIR  &= ~V_THUMB;                       // Direction = input

    // P1.6 UCA0RXD
    P1SEL0 |=  UCA0RXD;                       // USCI_A0 UART operation
    P1SEL1 &= ~UCA0RXD;                       // USCI_A0 UART operation

    // P1.7 UCA0TXD
    P1SEL0 |=  UCA0TXD;                       // USCI_A0 UART operation
    P1SEL1 &= ~UCA0TXD;                       // USCI_A0 UART operation
}


// Port 2
//------------------------------------------------------------------------------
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
    P2DIR  &= ~CHECK_BAT;                     // Direction = input

    // P2.2 IR_LED
    P2SEL0 &= ~IR_LED;                        // IR_LED GPIO operation
    P2SEL1 &= ~IR_LED;                        // IR_LED GPIO operation
    P2OUT  &= ~IR_LED;                        // Initial Value = Low / Off
    P2DIR  &= ~IR_LED;                        // Direction = input

    // P2.3 SW2 - input with pull-up
    P2SEL0 &= ~SW2;                           // SW2 GPIO operation
    P2SEL1 &= ~SW2;                           // SW2 GPIO operation
    P2OUT  |=  SW2;                           // Configure pullup resistor
    P2DIR  &= ~SW2;                           // Direction = Input
    P2REN  |=  SW2;                           // Enable pullup resistor
    P2IES  |=  SW2;                           // Set Interrupt Edge Select to Button Press (High to Low)
    P2IFG  &= ~SW2;                           // Clear Interrupt Flag
    P2IE   |=  SW2;                           // Locally enable the Port 2 interrupt for SW1

    // P2.4 IOT_RUN_RED
    P2SEL0 &= ~IOT_RUN_CPU;                   // IOT_RUN_CPU GPIO operation
    P2SEL1 &= ~IOT_RUN_CPU;                   // IOT_RUN_CPU GPIO operation
    P2OUT  &= ~IOT_RUN_CPU;                   // Initial Value = Low / Off
    P2DIR  &= ~IOT_RUN_CPU;                   // Direction = input

    // P2.5 DAC_ENB
    P2SEL0 &= ~DAC_ENB;                       // DAC_ENB GPIO operation
    P2SEL1 &= ~DAC_ENB;                       // DAC_ENB GPIO operation
    P2OUT  &= ~DAC_ENB;                       // Initial Value = Low / Off
    P2DIR  &= ~DAC_ENB;                       // Direction = input

    // P2.6 LFXOUT
    P2SEL0 &= ~LFXOUT;                        // LFXOUT operation
    P2SEL1 |=  LFXOUT;                        // LFXOUT operation

    // P2.7 LFXIN
    P2SEL0 &= ~LFXIN;                         // LFXIN operation
    P2SEL1 |=  LFXIN;                         // LFXIN operation
}


// Port 3
//------------------------------------------------------------------------------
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
    P3SEL0 &= ~DAC_CNTL;                      // DAC_CNTL GPIO operation
    P3SEL1 &= ~DAC_CNTL;                      // DAC_CNTL GPIO operation
    P3OUT  &= ~DAC_CNTL;                      // Initial Value = Low / Off
    P3DIR  &= ~DAC_CNTL;                      // Direction = input

    // P3.6 IOT_LINK_CPU
    P3SEL0 &= ~IOT_LINK_GRN;                  // IOT_LINK_GRN GPIO operation
    P3SEL1 &= ~IOT_LINK_GRN;                  // IOT_LINK_GRN GPIO operation
    P3OUT  &= ~IOT_LINK_GRN;                  // Initial Value = Low / Off
    P3DIR  &= ~IOT_LINK_GRN;                  // Direction = input

    // P3.7 IOT_EN_CPU
    P3SEL0 &= ~IOT_EN;                        // IOT_EN GPIO operation
    P3SEL1 &= ~IOT_EN;                        // IOT_EN GPIO operation
    P3OUT  &= ~IOT_EN;                        // Initial Value = Low / Off
    P3DIR  &= ~IOT_EN;                        // Direction = input

}


// Port 4
//------------------------------------------------------------------------------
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
void Init_Port_5(void) {

    P5DIR  = 0x00;                            // Initialize all Port 5 pins as Inputs
    P5OUT  = 0x00;                            // Initialize all Port 5 outputs to Low

    // P5.0 V_BAT
    P5SEL0 &= ~V_BAT;                         // V_BAT GPIO operation
    P5SEL1 &= ~V_BAT;                         // V_BAT GPIO operation
    P5DIR  &= ~V_BAT;                         // Direction = input

    // P5.1 V_5_0
    P5SEL0 &= ~V_5_0;                         // V_5_0 GPIO operation
    P5SEL1 &= ~V_5_0;                         // V_5_0 GPIO operation
    P5DIR  &= ~V_5_0;                         // Direction = input

    // P5.2 V_DAC
    P5SEL0 &= ~V_DAC;                         // V_DAC GPIO operation
    P5SEL1 &= ~V_DAC;                         // V_DAC GPIO operation
    P5DIR  &= ~V_DAC;                         // Direction = input

    // P5.3 V_3_3
    P5SEL0 &= ~V_3_3;                         // V_3_3 GPIO operation
    P5SEL1 &= ~V_3_3;                         // V_3_3 GPIO operation
    P5DIR  &= ~V_3_3;                         // Direction = input

    // P5.4 IOT_BOOT
    P5SEL0 &= ~IOT_BOOT;                      // IOT_BOOT GPIO operation
    P5SEL1 &= ~IOT_BOOT;                      // IOT_BOOT GPIO operation
    P5DIR  &= ~IOT_BOOT;                      // Direction = input

    // P5.5-P5.7 unused - inputs
    P5DIR  &= ~(BIT5 | BIT6 | BIT7);          // Direction = input

}

// Port 6
//------------------------------------------------------------------------------
void Init_Port_6(void) {

    P6DIR  = 0x00;                            // Initialize all Port 6 pins as Inputs
    P6OUT  = 0x00;                            // Initialize all Port 6 outputs to Low

    // P6.0 LCD_BACKLITE
    P6SEL0 &= ~LCD_BACKLITE;                  // LCD_BACKLITE GPIO operation
    P6SEL1 &= ~LCD_BACKLITE;                  // LCD_BACKLITE GPIO operation
    P6OUT  |=  LCD_BACKLITE;                  // Initial Value = ON
    P6DIR  |=  LCD_BACKLITE;                  // Direction = output

    // P6.1 R_FORWARD
    P6SEL0 &= ~R_FORWARD;                     // R_FORWARD GPIO operation
    P6SEL1 &= ~R_FORWARD;                     // R_FORWARD GPIO operation
    P6OUT  &= ~R_FORWARD;                     // Initial Value = Low / Off
    P6DIR  |=  R_FORWARD;                     // Direction = output


    // P6.2 R_REVERSE
    P6SEL0 &= ~R_REVERSE;                     // R_REVERSE GPIO operation
    P6SEL1 &= ~R_REVERSE;                     // R_REVERSE GPIO operation
    P6OUT  &= ~R_REVERSE;                     // Initial Value = Low / Off
    P6DIR  |=  R_REVERSE;                     // Direction = output

    // P6.3 L_FORWARD
    P6SEL0 &= ~L_FORWARD;                     // L_FORWARD GPIO operation
    P6SEL1 &= ~L_FORWARD;                     // L_FORWARD GPIO operation
    P6OUT  &= ~L_FORWARD;                     // Initial Value = Low / Off
    P6DIR  |=  L_FORWARD;                     // Direction = output

    // P6.4 L_REVERSE
    P6SEL0 &= ~L_REVERSE;                     // L_REVERSE GPIO operation
    P6SEL1 &= ~L_REVERSE;                     // L_REVERSE GPIO operation
    P6OUT  &= ~L_REVERSE;                     // Initial Value = Low / Off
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
