
#ifndef MOVEMENT_H
#define MOVEMENT_H

typedef enum {
    POSTER_IDLE, POSTER_ENTRY, POSTER_IR_SETTLE, POSTER_APPROACH, POSTER_ADVANCE,
    POSTER_INTERCEPT, POSTER_ALIGN, POSTER_ALIGN_ADJUST, POSTER_ALIGN_CHECK,
    POSTER_TRAVEL_WAIT, POSTER_TRAVEL, POSTER_CIRCLE_WAIT, POSTER_CIRCLE,
    POSTER_EXIT_WAIT, POSTER_EXIT_TURN, POSTER_EXIT_SETTLE, POSTER_EXIT_DRIVE,
    POSTER_EXIT_PAUSE, POSTER_DONE, POSTER_ERROR
} Poster_State;

unsigned char Movement_Start(unsigned long now, unsigned int entry_ms, unsigned char clockwise);
unsigned char Movement_Exit(unsigned long now, unsigned char clockwise);
void Movement_Stop(void);                // Turn off motors, emitter and ADC sampling after an abort.
void Movement_Process(unsigned long now); // Service one poster state in foreground.
Poster_State Movement_Status(void);       // Current route stage for drive control and the LCD.
const char *Movement_Label(void);        // Fixed-width LCD status when the poster route owns the car.

#endif
