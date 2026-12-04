#ifndef MOTORS_H_
#define MOTORS_H_

#define F_CPU 16000000UL
#include <avr/io.h>


void motors_init(void);
void motors_sleep(void);
void set_motor1(uint8_t duty, uint8_t dir);
void set_motor2(uint8_t duty, uint8_t dir);


// init both motors on pins
void motors_init(void) {
	// Set PD6 (OC0A) and PD5 (OC0B) as outputs for motor PWM 1
	DDRD |= (1 << DDD6) | (1 << DDD5);
	
	// Timer 0 Fast PWM Mode (WGM02=0, WGM01=1, WGM00=1)
	// Non-inverting on OC0A (COM0A1=1, COM0A0=0)
	// Inverted on OC0B (COM0B1=1, COM0B0=1)
	TCCR0A = (1 << COM0A1) | (1 << COM0B1) | (1 << COM0B0) | (1 << WGM01) | (1 << WGM00);
	
	// Start Timer 0 with Prescaler = 1024 -> ~61.04 Hz PWM frequency
	TCCR0B = (1 << CS02) | (1 << CS00);
    

    // Set PB1 (OC1A) and PB2 (OC1B) as outputs for motor PWM 2
    DDRB |= (1 << DDB2) | (1 << DDB1);

    // Timer1 8-bit Fast PWM Mode (WGM13=0, WGM12=1, WGM11=0, WGM10=1)
    // Non-inverting on OC1A (COM1A1=1, COM1A0=0)
    // Inverting on OC1B (COM1B1=1, COM1B0=1)
    TCCR1A = (1 << COM1A1) | (1 << COM1B1) | (1 << COM1B0) | (1 << WGM10);

    // Start Timer1 with Prescaler = 1024 -> ~61.04 Hz PWM frequency (at 16 MHz)
    TCCR1B = (1 << WGM12) | (1 << CS12) | (1 << CS10);

}

// stop motors
void motors_sleep(void) {
    // Disconnect PWM on Timer0 (PD5/PD6) and Timer1 (PB1/PB2) and drive low
	TCCR0A &= ~((1 << COM0A1) | (1 << COM0A0) | (1 << COM0B1) | (1 << COM0B0));
	TCCR1A &= ~((1 << COM1A1) | (1 << COM1A0) | (1 << COM1B1) | (1 << COM1B0));
	PORTD &= ~((1 << PORTD5) | (1 << PORTD6));
	PORTB &= ~((1 << PORTB1) | (1 << PORTB2));
}

// set motor1 to chosen duty cycle and direction using the L293D Quadruple Half-H Drivers
void set_motor1(uint8_t duty, uint8_t dir) {
    if (duty == 0) {
        // Stop / coast: disconnect Timer0 OC0A/OC0B and pull PD5, PD6 LOW
        TCCR0A &= ~((1 << COM0A1) | (1 << COM0A0) | (1 << COM0B1) | (1 << COM0B0));
        PORTD &= ~((1 << PORTD6) | (1 << PORTD5));
    } else {
        // Re-enable Timer0 PWM output modes if previously stopped
        TCCR0A |= (1 << COM0A1) | (1 << COM0B1) | (1 << COM0B0);

        if(!dir) {
            OCR0A = duty;
            OCR0B = duty;
        } else {
            OCR0A = 255 - duty;
            OCR0B = 255 - duty; 
        }
    }
}

// set motor2 to chosen duty cycle and direction using the L293D Quadruple Half-H Drivers
void set_motor2(uint8_t duty, uint8_t dir) {
	if (duty == 0) {
		// Stop / coast: disconnect Timer1 OC1A/OC1B and pull PB1, PB2 LOW
		TCCR1A &= ~((1 << COM1A1) | (1 << COM1A0) | (1 << COM1B1) | (1 << COM1B0));
		PORTB &= ~((1 << PORTB1) | (1 << PORTB2));
	} else {
		// Re-enable Timer1 PWM output modes if previously stopped
		TCCR1A |= (1 << COM1A1) | (1 << COM1B1) | (1 << COM1B0);

		if (!dir) {
			OCR1A = duty;
			OCR1B = duty;
		} else {
			OCR1A = 255 - duty;
			OCR1B = 255 - duty;
		}
	}
}


#endif /* MOTORS_H_ */