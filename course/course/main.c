/*
Main of the project, creates different behaviours and adds randomness to the robot.
*/


#include <avr/io.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define F_CPU 16000000UL

#include "adc.h"
#include "io.h"
#include "motors.h"
#include "timers.h"
#include "communication.h"
#include "lcd_custom.h"

// conditions of sleep mode (delay and ADC threshold)
#define IDLE_TIMEOUT_MS 30000U
#define ADC_THRESHOLD   80U

// eye palettes
const grb_t normal_eyes_palette[] = {
	{ .g = 0,   .r = 255, .b = 255   },
	{ .g = 255, .r = 0,   .b = 0     },
	{ .g = 0,   .r = 0,   .b = 255   },
	{ .g = 0,   .r = 120, .b = 255   },
};

const grb_t angry_eyes_palette[] = {
	{ .g = 0,   .r = 255, .b = 0     },
	{ .g = 100, .r = 255, .b = 100   },
	{ .g = 0,   .r = 255, .b = 150   },
	{ .g = 150, .r = 255, .b = 0     },
};

const grb_t *eyes_palette = normal_eyes_palette;
uint8_t eyes_palette_size = 4;


// motor speed bank
const uint8_t normal_duty_cycle_bank[] = {80,120,150,180};
const uint8_t angry_duty_cycle_bank[]  = {150,180,200,230};
const uint8_t *duty_cycle_bank = normal_duty_cycle_bank;
uint8_t duty_cycle_bank_size = 4;

// motor direction bank
const uint8_t normal_motor_dir_bank[] = {1,1,1,1,1,1,1,0,0,0};
const uint8_t angry_motor_dir_bank[]  = {0,0,0,0,0,1,1,1,1,1};
const uint8_t *motor_dir_bank = normal_motor_dir_bank;
uint8_t motor_dir_bank_size = 10;

// delays bank
uint16_t delay_bank[] = {1000,2000,5000,7000,8000,10000};
uint8_t delay_bank_size = 6;


uint8_t nb_sounds = 5; // number of different sound that can be played for a behaviour
uint8_t sound_prefix = 0; // different sounds between 01...09 and 11...19 (depends on behaviour)

// messages for lcd screen
const char *normal_message_bank[] = {"Hi! I am Q3-T1\0", "This is so fun\0", "Happy :)\0", "I love ES!\0"};
const char *angry_message_bank[]  = {"I am angry\0", "Grrrrr\0", "Bloody weather\0", "Go away >:(\0"};
const char **message_bank = normal_message_bank;
uint8_t message_bank_size = 4;


// ids for independant delays
uint8_t id_sleep = 0;
uint8_t id_motor_update = 1;
uint8_t id_eyes_update = 2;
uint8_t id_lcd_update = 3;
uint8_t id_sound_update = 4;


// flag to not spam pet sound
uint8_t played_pat_sound = 0;


// changes behaviour depending on card detected by PN532, can easily add new cards
void change_behaviour(uint8_t behaviour) {
	// "angry" behaviour
	if (behaviour == 0x8B) {
		// change eye color(s)
		eyes_palette = angry_eyes_palette;
		eyes_palette_size = 4;

		// change motor speed
		duty_cycle_bank = angry_duty_cycle_bank;
		duty_cycle_bank_size = 4;

		// change motor randomness
		motor_dir_bank = angry_motor_dir_bank;
		motor_dir_bank_size = 10;

		// change sound bank
		sound_prefix = 1;

		// change text lcds
		message_bank = angry_message_bank;
		message_bank_size = 4;

		// other behaviour (default happy)
		} else {
		// change eye color(s)
		eyes_palette = normal_eyes_palette;
		eyes_palette_size = 4;

		// change motor speed
		duty_cycle_bank = normal_duty_cycle_bank;
		duty_cycle_bank_size = 4;

		// change motor randomness
		motor_dir_bank = normal_motor_dir_bank;
		motor_dir_bank_size = 10;

		// change sound bank
		sound_prefix = 0;

		// change text lcds
		message_bank = normal_message_bank;
		message_bank_size = 4;
	}

	// for immediate update
	passive_delay_start(id_motor_update, 0);
	passive_delay_start(id_eyes_update, 0);
	passive_delay_start(id_lcd_update, 0);
	passive_delay_start(id_sound_update, 0);
}

int main(void) {
	// init all components
	twi_init();
	adc_init();
	Timer2_init();
	init_eyes();
	motors_init();
	lcd_init();
	sei();

	// random seed
	srand(time(NULL));
	

	// start all delays
	passive_delay_start(id_sleep, IDLE_TIMEOUT_MS);
	passive_delay_start(id_motor_update, 0);
	passive_delay_start(id_eyes_update, 0);
	passive_delay_start(id_lcd_update, 0);
	passive_delay_start(id_sound_update, 2000);

	while (1) {
		// check if new card detected
		uint8_t uid_len = 0;
		const uint8_t *uid = poll_pn532(&uid_len);
		if (uid != NULL && uid_len > 0) {
			uint8_t id_card = identify_uid();
			change_behaviour(id_card);
		}

		// check if petting
		uint16_t sensor = adc_read_smoothed();

		// if petting
		if (sensor > ADC_THRESHOLD) {
			// stop motors
			set_motor1(0, 0);
			set_motor2(0, 0);

			// play sound if possible
			if (!played_pat_sound) {
				uint8_t pat_sound = 6 + 10 * sound_prefix;
				esp32_send(&pat_sound, 1);
				played_pat_sound = 1;

				passive_delay_start(id_sound_update, 2000);
			}

			// reset flag when possible
			if (passive_delay_done(id_sound_update)) {
				played_pat_sound = 0;
				passive_delay_start(id_sound_update, 2000);
			}

			// 2s delay before leaving
			passive_delay_start(id_motor_update, 2000);

			// Reset idle timer when active
			passive_delay_start(id_sleep, IDLE_TIMEOUT_MS);
		}

		// if entering sleep mode
		if (passive_delay_done(id_sleep)) {
			// switch off eyes
			grb_t close_eye = { .g = 0,   .r = 0, .b = 0   };
			change_color_R(close_eye);
			change_color_L(close_eye);

			// change lcd screen message
			print_message("Sleeping\0");

			// enter sleep mode
			enter_adc_sleep(ADC_THRESHOLD);

			// when leaving sleep mode
			// Restart idle timer right after waking up
			passive_delay_start(id_sleep, IDLE_TIMEOUT_MS);

			// switch on eyes and change lcd
			passive_delay_start(id_eyes_update, 0);
			passive_delay_start(id_lcd_update, 0);

			// play wake up sound
			uint8_t wake_sound = 7 + 10 * sound_prefix;
			esp32_send(&wake_sound, 1);
			passive_delay_start(id_sound_update, 8000);

			passive_delay_start(id_motor_update, 2000);
		}

		// change motors randomly
		if (passive_delay_done(id_motor_update)) {
			uint8_t new_duty_1 = duty_cycle_bank[rand() % duty_cycle_bank_size];
			uint8_t new_duty_2 = duty_cycle_bank[rand() % duty_cycle_bank_size];

			uint8_t new_dir_1 = motor_dir_bank[rand() % motor_dir_bank_size];
			uint8_t new_dir_2 = motor_dir_bank[rand() % motor_dir_bank_size];

			set_motor1(new_duty_1, new_dir_1);
			set_motor2(new_duty_2, new_dir_2);

			uint8_t next_update = rand() % delay_bank_size;
			passive_delay_start(id_motor_update, delay_bank[next_update]);
		}

		// change eyes randomly
		if (passive_delay_done(id_eyes_update)) {
			uint8_t new_color_R = rand() % eyes_palette_size;
			uint8_t new_color_L = rand() % eyes_palette_size;

			change_color_R(eyes_palette[new_color_R]);
			change_color_L(eyes_palette[new_color_L]);

			uint8_t next_update = rand() % delay_bank_size;
			passive_delay_start(id_eyes_update, delay_bank[next_update] + 2000);
		}

		// display new message randomly
		if (passive_delay_done(id_lcd_update)) {
			uint8_t new_text = (rand() % message_bank_size);
			print_message(message_bank[new_text]);

			uint8_t next_update = rand() % delay_bank_size;
			passive_delay_start(id_lcd_update, delay_bank[next_update] + 2000);
		}


		// play sound randomly
		if (passive_delay_done(id_sound_update)) {
			uint8_t new_sound = (rand() % nb_sounds) + 1;
			new_sound += 10 * sound_prefix;
			esp32_send(&new_sound, 1);

			uint8_t next_update = rand() % delay_bank_size;
			passive_delay_start(id_sound_update, delay_bank[next_update] + 4000);
		}
	}

	return 0;
}