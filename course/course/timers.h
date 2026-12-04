#ifndef TIMERS_H_
#define TIMERS_H_

#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/sleep.h>

#include "motors.h"

#define NUM_SOFT_TIMERS 5

static volatile uint16_t _soft_ms[NUM_SOFT_TIMERS] = {0};
static volatile uint8_t  _soft_done[NUM_SOFT_TIMERS] = {0};
static volatile uint16_t _adc_wake_threshold = 0;
static volatile uint8_t  _adc_woke_flag = 0;


void Timer2_init(void);
void passive_delay_start(uint8_t id, uint16_t ms);
uint8_t passive_delay_done(uint8_t id);



// init Timer2 to CTC mode so each cycle is 1ms
void Timer2_init(void) {
	// CTC mode, 1 ms tick at 16 MHz with prescaler 64 (250,000 Hz / 1000 = 250 counts -> 0..249)
	TCCR2A = (1 << WGM21);
	OCR2A = 249;

	// Enable Timer2 Compare A interrupt and start Timer2 (prescaler 64)
	TIMSK2 |= (1 << OCIE2A);
	TCCR2B = (1 << CS22);
}

// star a passive delay for an id (multiple ids can have a delay simultanuously)
void passive_delay_start(uint8_t id, uint16_t ms) {
	if (id >= NUM_SOFT_TIMERS) return;

	cli();
	if (ms == 0) {
		_soft_ms[id] = 0;
		_soft_done[id] = 1;
	} else {
		_soft_ms[id] = ms;
		_soft_done[id] = 0;
	}
	sei();
}

// check if chosen id timer is done
uint8_t passive_delay_done(uint8_t id) {
	uint8_t done = 0;
	if (id >= NUM_SOFT_TIMERS) return 0;

	cli();
	if (_soft_done[id]) {
		done = 1;
		_soft_done[id] = 0;
	}
	sei();

	return done;
}

// update all delays each millisecond
ISR(TIMER2_COMPA_vect) {
	for (uint8_t i = 0; i < NUM_SOFT_TIMERS; i++) {
		if (_soft_ms[i] > 0) {
			_soft_ms[i]--;
			if (_soft_ms[i] == 0) {
				_soft_done[i] = 1;
			}
		}
	}
}




ISR(ADC_vect) {
	uint16_t val = ADC;
	if (val > _adc_wake_threshold) {
		_adc_woke_flag = 1;
		// Stop auto-triggering and ADC interrupt once threshold is crossed
		ADCSRA &= ~((1 << ADATE) | (1 << ADIE));
	}
}

// Enters ADC Noise Reduction sleep and wakes when ADC0 > threshold (0..1023)
void enter_adc_sleep(uint16_t threshold) {
	// stop motors
	motors_sleep();

	// Save existing ADC configuration so polling mode can be restored on wake
	uint8_t saved_admux = ADMUX;
	uint8_t saved_adcsra = ADCSRA;
	uint8_t saved_adcsrb = ADCSRB;

	cli();
	_adc_wake_threshold = threshold;
	_adc_woke_flag = 0;
	sei();

	// Select ADC0 with AVcc reference and free-running mode
	ADMUX = (ADMUX & 0xF0) | (1 << REFS0);
	ADCSRB = 0;

	// Keep ADC enabled, keep prescaler bits if already set (or default to /128), enable auto-trigger + interrupt + start
	uint8_t prescaler_bits = saved_adcsra & ((1 << ADPS2) | (1 << ADPS1) | (1 << ADPS0));
	if (prescaler_bits == 0) {
		prescaler_bits = (1 << ADPS2) | (1 << ADPS1) | (1 << ADPS0);
	}
	ADCSRA = (1 << ADEN) | (1 << ADATE) | (1 << ADIE) | (1 << ADSC) | prescaler_bits;

	set_sleep_mode(SLEEP_MODE_ADC);
	sleep_enable();

	while (1) {
		cli();
		if (_adc_woke_flag) {
			sei();
			break;
		}
		sei();
		sleep_cpu();
	}

	sleep_disable();

	// Restore previous ADC registers for normal adc_read() polling
	ADCSRB = saved_adcsrb;
	ADMUX = saved_admux;
	ADCSRA = saved_adcsra;

	// switch motors back on
	motors_init();
}

#endif /* TIMERS_H_ */