#include <stdlib.h>
#include <math.h>
#include "motor-control.h"
#include "stm32l476xx.h"

#define GPIO_MOTOR GPIOC

int cw_sequence[4]  = {0b1100, 0b1001, 0b0011, 0b0110};
int ccw_sequence[4] = {0b1100, 0b0110, 0b0011, 0b1001};

void motor_init() {
	SysTick->CTRL = 0;
	SysTick->LOAD = 32000;
	SysTick->CTRL |= SysTick_CTRL_CLKSOURCE_Msk;
	NVIC_EnableIRQ(SysTick_IRQn);
	
  RCC->AHB2ENR |= RCC_AHB2ENR_GPIOCEN;
	GPIO_MOTOR->MODER &= ~0xFF;
	GPIO_MOTOR->MODER |=  0x55;
	GPIO_MOTOR->OTYPER &= ~0xF;
}

void enable_systick() {
	SysTick->VAL = 0;
	SysTick->CTRL |= SysTick_CTRL_TICKINT_Msk;
	SysTick->CTRL |= SysTick_CTRL_ENABLE_Msk;
}
void disable_systick() {
	SysTick->CTRL &= ~SysTick_CTRL_TICKINT_Msk;
	SysTick->CTRL &= ~SysTick_CTRL_ENABLE_Msk;
}

// 0 when there is no active rotation
int total_steps = 2048;
volatile int step_direction = 0;
volatile int desired_rotation_step = 0;
volatile int current_rotation_step = 0;
volatile int phase = 0;
volatile int n_countdown = -1;

void finalize_motor_turn() {
	step_direction = 0;
	// phase = 0;
	GPIO_MOTOR->ODR &= ~0xF;
	if (n_countdown == 0) {
		n_countdown = -1;
		disable_systick();
	} else {
		n_countdown = 800;
	}
}

int bound_step(int step) {
	if (step < 0) return step + total_steps;
	if (step >= total_steps) return step - total_steps;
	return step;
}

void motor_handle_systick() {
	if (n_countdown > 0) {
		n_countdown--;
		if (n_countdown == 0) {
			motor_turn_to(0, NULL);
			n_countdown = 0;
		}
		return;
	}

	GPIO_MOTOR->ODR &= ~0xF;
	GPIO_MOTOR->ODR |= (step_direction == 1 ? ccw_sequence : cw_sequence)[phase];

	phase++;
	if (phase >= 4) {
		phase = 0;
	}
	
	current_rotation_step = bound_step(current_rotation_step + step_direction);
	if (current_rotation_step == desired_rotation_step) {
		finalize_motor_turn();
	}
}

int signum(int val) {
	return (0 < val) - (val < 0);
}
int abs(int val) {
	return val * signum(val);
}
int step_from_degrees(double bearing_deg) {
	int step = round(bearing_deg / 360 * total_steps);
	if (step == total_steps) return 0;
	return bound_step(step);
}

/**
 * Cancel any rotation that may be going on when this is invoked
 */
void motor_turn_to(double bearing_deg, void when_done(void)) {
	n_countdown = -1;
	desired_rotation_step = step_from_degrees(bearing_deg);
	// Would the non-cylical from current state to the desired state
	int steps_diff = desired_rotation_step - current_rotation_step;
	int does_path_wind_positive = signum(steps_diff); // What's the closest way to reach bearing_deg from rotation_step?
	int is_obvious_path_silly = abs(steps_diff) > total_steps / 2;
	
	step_direction = signum(does_path_wind_positive * (is_obvious_path_silly ? -1 : 1));
	enable_systick();
}
