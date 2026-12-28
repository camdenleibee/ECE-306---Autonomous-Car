#ifndef FUNCTIONS_H
#define FUNCTIONS_H

// Hardware initialization and global interrupt enable.
void Init_Conditions(void);
void Init_Clocks(void);
void Init_LEDs(void);
void Init_Ports(void);
void Init_ADC(void);
void Init_DAC(void);
void Init_Timer_B0(void);
void Init_Timer_B1(void);
void Init_Timer_B3(void);
void enable_interrupts(void);

// Timer B0 calls the DAC ramp once per overflow.
void DAC_Ramp_Process(void);

// LCD driver and foreground display tasks.
void Init_LCD(void);
void LCD_Backlight_Set(unsigned char enabled); // Switch TB3.1 between off and 50% PWM.
void Display_Update(char p_L1, char p_L2, char p_L3, char p_L4);
void Display_Process(void);

#endif
