#ifndef MOTOR_CONTROL_H
#define MOTOR_CONTROL_H

void motor_init();
void motor_turn_to(double bearing_deg, void when_done(void));

void motor_handle_systick(); 

#endif
