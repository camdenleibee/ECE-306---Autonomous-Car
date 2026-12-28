// States of the Project 5 motion sequence
enum { M_IDLE, M_WAIT, M_FORWARD, M_REVERSE, M_PAUSE, M_CW, M_CCW, M_DONE };

extern volatile unsigned char motion_state;
extern volatile unsigned char seq_active;

void Init_Seq_Timer(void);
void Start_Sequence(void);
void Motion_Display(void);
